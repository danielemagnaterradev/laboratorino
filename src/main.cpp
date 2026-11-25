#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>

// Assegna un ID univoco al sensore
Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);

void setup(void) {
  Serial.begin(115200);
  while (!Serial) delay(10);

  Serial.println("Inizializzazione ADXL345...");
  
  if(!accel.begin()) {
    Serial.println("Sensore ADXL345 non trovato! Controlla i collegamenti I2C.");
    while(1);
  }

  // Imposta il range di misura (±2g, ±4g, ±8g, ±16g)
  accel.setRange(ADXL345_RANGE_16_G);
  Serial.println("ADXL345 pronto.");
}

void loop(void) {
  sensors_event_t event;
  accel.getEvent(&event);

  Serial.print("X: "); Serial.print(event.acceleration.x); Serial.print(" m/s²  |  ");
  Serial.print("Y: "); Serial.print(event.acceleration.y); Serial.print(" m/s²  |  ");
  Serial.print("Z: "); Serial.print(event.acceleration.z); Serial.println(" m/s²");

  delay(500);
}