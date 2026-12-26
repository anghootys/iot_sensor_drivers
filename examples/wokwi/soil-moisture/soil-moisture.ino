#include "SoilMoistureDriver.h" // Potentiometer simulates the YL-69 analog output.

SoilMoistureDriver soilSensor;

void setup() {
  Serial.begin(115200);

  SoilMoistureConfig config;
  config.pin = 34;
  // The potentiometer stands in for the YL-69's analog output.
  config.dryRaw = 4095;
  config.wetRaw = 0;
  config.dryThresholdPercent = 30.0f;
  config.debug = true;
  DriverStatus status = soilSensor.begin(config);
  Serial.printf("Soil setup: %s\n", driverStatusToString(status));
}

void loop() {
  SoilMoistureOutput reading = soilSensor.read();
  if (reading.status == DriverStatus::Ok) {
    Serial.printf("Raw: %d, moisture: %.1f%%, soil: %s\n",
                  reading.rawValue, reading.moisturePercent,
                  reading.isDry ? "dry" : "not dry");
  } else {
    Serial.printf("Soil read: %s\n", driverStatusToString(reading.status));
  }
  delay(1000);
}
