#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include <DHT.h>
#include <DHT_U.h>
#include <MQUnifiedsensor.h>
#include <WiFi.h>
#include <PubSubClient.h>

#define         Board                   ("Esp32")
#define         Pin                     (25)  //Analog input 3 of your arduino
/***********************Software Related Macros************************************/
#define         Type                    ("MQ-2") //MQ2
#define         Voltage_Resolution      (5)
#define         ADC_Bit_Resolution      (10) // For arduino UNO/MEGA/NANO
#define         RatioMQ2CleanAir        (9.83) //RS / R0 = 9.83 ppm 

/*****************************Globals***********************************************/
MQUnifiedsensor MQ2(Board, Voltage_Resolution, ADC_Bit_Resolution, Pin, Type);
/*****************************Globals***********************************************/

#define DHTPIN 4
#define DHTTYPE DHT11

// Assegna un ID univoco al sensore
Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);
DHT_Unified dht(DHTPIN, DHTTYPE);

const char* ssid = "ITS FANO";
const char* password = "LabAcademy2020";
const char* mqtt_server = "10.2.0.45";
const int mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);
unsigned long lastMsg = 0;

// --- Impostazioni invio MQTT ---
const unsigned long INTERVALLO_INVIO = 5000;  // millisecondi tra un invio e il successivo
const bool USA_JSON = false;                   // true  = un solo messaggio JSON con tutti i valori
                                              // false = un messaggio per ogni valore, su topic separati

void callback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  Serial.printf("Messaggio ricevuto [%s]: %s\n", topic, msg.c_str());
}

void reconnect() {
  while (!client.connected()) {
    Serial.print("Connessione MQTT...");
    String clientId = "ESP32Client-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("connesso!");
      client.subscribe("esp32/test/in");
    } else {
      Serial.printf("fallita (rc=%d), riprovo tra 5s\n", client.state());
      delay(5000);
    }
  }
}


void setup(void) {
  Serial.begin(115200);
  while (!Serial) delay(10);
  MQ2.setRegressionMethod(1);
  MQ2.setA(574.25); MQ2.setB(-2.222);

  Serial.println("Inizializzazione ADXL345...");
  
  sensor_t sensor;
  dht.temperature().getSensor(&sensor);


  MQ2.init();

  Serial.print("Calibrating please wait.");
  float calcR0 = 0;
  for(int i = 1; i<=10; i ++)
  {
    MQ2.update(); // Update data, the arduino will read the voltage from the analog pin
    calcR0 += MQ2.calibrate(RatioMQ2CleanAir);
    Serial.print(".");
  }
  MQ2.setR0(calcR0/10);
  Serial.println("  done!.");
  
  if(isinf(calcR0)) {Serial.println("Warning: Connection issue, R0 is infinite (Open circuit detected) please check your wiring and supply"); while(1);}
  if(calcR0 == 0){Serial.println("Warning: Connection issue found, R0 is zero (Analog pin shorts to ground) please check your wiring and supply"); while(1);}
  /*****************************  MQ CAlibration ********************************************/ 

  MQ2.serialDebug(true);
  
  if(!accel.begin()) {
    Serial.println("Sensore ADXL345 non trovato! Controlla i collegamenti I2C.");
    while(1);

  }

  // Imposta il range di misura (±2g, ±4g, ±8g, ±16g)
  accel.setRange(ADXL345_RANGE_16_G);
  Serial.println("ADXL345 pronto.");
  dht.begin();
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nWiFi connesso, IP: %s\n", WiFi.localIP().toString().c_str());

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

// Converte un float in testo e lo pubblica sul topic indicato
bool publishFloat(const char* topic, float value, int decimals = 1) {
  char buf[16];
  snprintf(buf, sizeof(buf), "%.*f", decimals, value);
  return client.publish(topic, buf);
}

void loop(void) {
  sensors_event_t event;

  // --- Accelerometro ---
  // Copio i valori in variabili: "event" viene riusato qui sotto e li sovrascriverebbe
  accel.getEvent(&event);
  float ax = event.acceleration.x;
  float ay = event.acceleration.y;
  float az = event.acceleration.z;

  Serial.print("X: "); Serial.print(ax); Serial.print(" m/s²  |  ");
  Serial.print("Y: "); Serial.print(ay); Serial.print(" m/s²  |  ");
  Serial.print("Z: "); Serial.print(az); Serial.println(" m/s²");

  // --- DHT11 ---
  dht.temperature().getEvent(&event);
  float temp = event.temperature;
  Serial.print("Temperature: "); Serial.println(temp);

  dht.humidity().getEvent(&event);
  float hum = event.relative_humidity;
  Serial.print("Humidity: "); Serial.println(hum);

  // --- MQ-2: readSensor() restituisce la concentrazione in ppm ---
  MQ2.update(); // Update data, the arduino will read the voltage from the analog pin
  float correctionFactor = 0; // Optional environmental correction
  float ppm = MQ2.readSensor(false, correctionFactor);
  MQ2.serialDebug(); // Will print the table on the serial port

  delay(1000);
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // --- Invio MQTT ogni INTERVALLO_INVIO millisecondi ---
  unsigned long now = millis();
  if (now - lastMsg >= INTERVALLO_INVIO) {
    lastMsg = now;

    // Se una lettura non è valida salto l'invio: nel JSON finirebbe "nan" e non sarebbe più valido
    if (isnan(temp) || isnan(hum) || !isfinite(ppm)) {
      Serial.println("Lettura non valida, invio saltato");
      return;
    }

    if (USA_JSON) {
      // Un solo messaggio con tutti i valori
      char payload[160];
      snprintf(payload, sizeof(payload),
               "{\"temp\":%.1f,\"hum\":%.1f,\"x\":%.2f,\"y\":%.2f,\"z\":%.2f,\"gas\":%.1f}",
               temp, hum, ax, ay, az, ppm);

      if (client.publish("esp32/sensori", payload)) {
        Serial.printf("Pubblicato su esp32/sensori: %s\n", payload);
      } else {
        Serial.println("Publish fallita");
      }
    } else {
      // Un messaggio per ogni valore, ognuno sul proprio topic
      publishFloat("esp32/sensori/temperatura", temp, 1);
      publishFloat("esp32/sensori/umidita", hum, 1);
      publishFloat("esp32/sensori/gas", ppm, 1);
      publishFloat("esp32/sensori/accel/x", ax, 2);
      publishFloat("esp32/sensori/accel/y", ay, 2);
      publishFloat("esp32/sensori/accel/z", az, 2);
      Serial.println("Valori pubblicati sui topic esp32/sensori/...");
    }
  }
}