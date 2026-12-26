#include "Dht11Driver.h" // DHT11 on hardware; DHT22 protocol in Wokwi.

Dht11Driver climateSensor;

void setup() {
  Serial.begin(115200);

  Dht11Config config;
  config.pin = 27;
  config.debug = true;
  // Wokwi's sensor is a DHT22. Set this to false for a real DHT11.
  config.useDht22Protocol = true;
  DriverStatus status = climateSensor.begin(config);
  Serial.printf("DHT setup: %s\n", driverStatusToString(status));
}

void loop() {
  Dht11Output reading = climateSensor.read();
  if (reading.status == DriverStatus::Ok) {
    Serial.printf("Temperature: %.1f C, humidity: %.1f%%\n",
                  reading.temperatureC, reading.humidityPercent);
  } else {
    Serial.printf("DHT read: %s\n", driverStatusToString(reading.status));
  }
  delay(2000);
}
