#ifndef LDR_DRIVER_H
#define LDR_DRIVER_H

#include "DriverCommon.h"

struct LdrConfig {
  int pin = -1;                   // Analog input connected to the voltage divider.
  int brightnessThreshold = 2048; // Raw ADC threshold; equality counts as day.
  bool brighterWhenHigher = true;  // Set false if the divider's polarity is reversed.
  bool debug = false;
};

struct LdrOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  int rawValue = 0;
  bool isDay = false;
};

class LdrDriver {
 public:
  DriverStatus begin(const LdrConfig& config);
  LdrOutput read();

 private:
  LdrConfig config_;
  bool initialized_ = false;
};

#endif
