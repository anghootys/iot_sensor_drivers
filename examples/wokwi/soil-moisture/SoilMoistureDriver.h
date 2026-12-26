// Soil moisture driver for a YL-69 style resistive probe connected to an
// ADC input. The percentage is a linear estimate between the configured
// dry and wet raw readings - a calibration aid, not an absolute measure
// of soil water content.
#ifndef SOIL_MOISTURE_DRIVER_H
#define SOIL_MOISTURE_DRIVER_H

#include "DriverCommon.h"

struct SoilMoistureConfig {
  int pin = -1;                 // Analog input connected to the YL-69 module's AO.
  int dryRaw = 4095;           // Measured raw value in dry soil or air.
  int wetRaw = 0;              // Measured raw value in wet soil.
  float dryThresholdPercent = 30.0f;
  bool debug = false;
};

struct SoilMoistureOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  int rawValue = 0;
  float moisturePercent = 0.0f; // Calibrated estimate, not absolute water content.
  bool isDry = false;
};

class SoilMoistureDriver {
 public:
  DriverStatus begin(const SoilMoistureConfig& config);
  SoilMoistureOutput read();

 private:
  SoilMoistureConfig config_;
  bool initialized_ = false;
};

#endif
