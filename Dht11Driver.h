#ifndef DHT11_DRIVER_H
#define DHT11_DRIVER_H

#include "DriverCommon.h"
#include <DHT.h>

struct Dht11Config {
  int pin = -1;
  bool debug = false;
  // Wokwi simulates DHT22, not DHT11. Leave false for a real DHT11.
  bool useDht22Protocol = false;
};

struct Dht11Output {
  DriverStatus status = DriverStatus::NotInitialized;
  float temperatureC = 0.0f;
  float humidityPercent = 0.0f;
};

class Dht11Driver {
 public:
  Dht11Driver() = default;
  ~Dht11Driver();
  Dht11Driver(const Dht11Driver&) = delete;
  Dht11Driver& operator=(const Dht11Driver&) = delete;

  DriverStatus begin(const Dht11Config& config);
  // Measurements are cached for two seconds, including failed attempts.
  Dht11Output read();

 private:
  DHT* sensor_ = nullptr;
  bool debug_ = false;
  bool hasAttempt_ = false;
  unsigned long lastAttemptMs_ = 0;
  Dht11Output lastOutput_;
};

#endif
