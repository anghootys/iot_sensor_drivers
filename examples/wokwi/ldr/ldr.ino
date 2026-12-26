#include "LdrDriver.h" // Wokwi photoresistor module.

LdrDriver lightSensor;

void setup() {
  Serial.begin(115200);

  LdrConfig config;
  config.pin = 35;
  config.brightnessThreshold = 2000;
  // On Wokwi's photoresistor module, the raw value decreases as light increases.
  config.brighterWhenHigher = false;
  config.debug = true;
  DriverStatus status = lightSensor.begin(config);
  Serial.printf("LDR setup: %s\n", driverStatusToString(status));
}

void loop() {
  LdrOutput reading = lightSensor.read();
  if (reading.status == DriverStatus::Ok) {
    Serial.printf("Raw: %d, time: %s\n", reading.rawValue,
                  reading.isDay ? "day" : "night");
  } else {
    Serial.printf("LDR read: %s\n", driverStatusToString(reading.status));
  }
  delay(1000);
}
