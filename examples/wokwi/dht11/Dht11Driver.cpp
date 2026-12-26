#include "Dht11Driver.h"

#include <math.h>
#include <new>

Dht11Driver::~Dht11Driver() {
  delete sensor_;
}

DriverStatus Dht11Driver::begin(const Dht11Config& config) {
  delete sensor_;
  sensor_ = nullptr;
  debug_ = config.debug;
  hasAttempt_ = false;
  lastOutput_ = Dht11Output{};

  if (config.pin < 0 || config.pin > 255) {
    if (debug_) Serial.println("[DHT11] Invalid GPIO pin");
    return DriverStatus::InvalidConfig;
  }

  sensor_ = new (std::nothrow) DHT(static_cast<uint8_t>(config.pin),
                                   config.useDht22Protocol ? DHT22 : DHT11);
  if (!sensor_) {
    if (debug_) Serial.println("[DHT11] Could not allocate sensor");
    return DriverStatus::ReadError;
  }
  sensor_->begin();
  if (debug_) Serial.println("[DHT11] Initialized");
  return DriverStatus::Ok;
}

Dht11Output Dht11Driver::read() {
  if (!sensor_) return Dht11Output{};

  const unsigned long now = millis();
  if (hasAttempt_ && now - lastAttemptMs_ < 2000UL) return lastOutput_;
  hasAttempt_ = true;
  lastAttemptMs_ = now;

  // One library transaction produces both values, so a failure of either
  // invalidates both.
  const float humidity = sensor_->readHumidity();
  const float temperature = sensor_->readTemperature();
  lastOutput_ = Dht11Output{};
  if (isnan(humidity) || isnan(temperature)) {
    lastOutput_.status = DriverStatus::ReadError;
    if (debug_) Serial.println("[DHT11] Failed to read temperature or humidity");
  } else {
    lastOutput_.status = DriverStatus::Ok;
    lastOutput_.temperatureC = temperature;
    lastOutput_.humidityPercent = humidity;
    if (debug_) {
      Serial.printf("[DHT11] Temperature: %.1f C, humidity: %.1f%%\n", temperature, humidity);
    }
  }
  return lastOutput_;
}
