// Relay actuator driver for a GPIO driving a relay module. set(), on()
// and off() command the coil; read() reports the last commanded state,
// which is not physical contact feedback.
#ifndef RELAY_DRIVER_H
#define RELAY_DRIVER_H

#include "DriverCommon.h"

struct RelayConfig {
  int pin = -1;
  bool activeHigh = false; // Many relay modules are active-low.
  bool initialOn = false;  // Explicitly choose the initial commanded state.
  bool debug = false;
};

struct RelayOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  bool isOn = false; // Commanded state; this is not physical contact feedback.
};

class RelayDriver {
 public:
  DriverStatus begin(const RelayConfig& config);
  RelayOutput read() const;
  RelayOutput set(bool on);
  RelayOutput on();
  RelayOutput off();

 private:
  RelayConfig config_;
  bool initialized_ = false;
  bool isOn_ = false;
};

#endif
