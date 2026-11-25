#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include <DHT.h>
#include <DHT_U.h>
#include <MQUnifiedsensor.h>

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
}

void loop(void) {
  sensors_event_t event;
  accel.getEvent(&event);


  Serial.print("X: "); Serial.print(event.acceleration.x); Serial.print(" m/s²  |  ");
  Serial.print("Y: "); Serial.print(event.acceleration.y); Serial.print(" m/s²  |  ");
  Serial.print("Z: "); Serial.print(event.acceleration.z); Serial.println(" m/s²");
  
  dht.temperature().getEvent(&event);

  Serial.print("Temperature: "); Serial.println(event.temperature);

  dht.humidity().getEvent(&event);
  
  Serial.print("Humidity: "); Serial.println(event.relative_humidity);

  MQ2.update(); // Update data, the arduino will read the voltage from the analog pin
  float correctionFactor = 0; // Optional environmental correction
  MQ2.readSensor(false, correctionFactor); // Sensor will read PPM concentration using the model, a and b values set previously or from the setup
  MQ2.serialDebug(); // Will print the table on the serial port

  delay(1000);
}