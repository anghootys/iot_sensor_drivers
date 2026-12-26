#include "SoilMoistureDriver.h"

#include <math.h>

DriverStatus SoilMoistureDriver::begin(const SoilMoistureConfig& config) {
  initialized_ = false;
  config_ = config;
  if (config.pin < 0 || config.pin > 255 || config.dryRaw < 0 || config.wetRaw < 0 ||
      config.dryRaw == config.wetRaw || !isfinite(config.dryThresholdPercent) ||
      config.dryThresholdPercent < 0.0f || config.dryThresholdPercent > 100.0f) {
    if (config.debug) Serial.println("[Soil] Invalid configuration");
    return DriverStatus::InvalidConfig;
  }
  pinMode(config.pin, INPUT);
  initialized_ = true;
  if (config.debug) Serial.println("[Soil] Initialized");
  return DriverStatus::Ok;
}

SoilMoistureOutput SoilMoistureDriver::read() {
  SoilMoistureOutput output;
  if (!initialized_) return output;
  output.rawValue = analogRead(config_.pin);
  // Map the raw value linearly between the configured dry and wet points;
  // either direction works because the two endpoints are user calibrated.
  float percent = 100.0f * (static_cast<float>(output.rawValue) - config_.dryRaw) /
                  (static_cast<float>(config_.wetRaw) - config_.dryRaw);
  if (percent < 0.0f) percent = 0.0f;
  if (percent > 100.0f) percent = 100.0f;
  output.moisturePercent = percent;
  output.isDry = percent <= config_.dryThresholdPercent;
  output.status = DriverStatus::Ok;
  if (config_.debug) {
    Serial.printf("[Soil] Raw: %d, moisture: %.1f%%, dry: %s\n",
                  output.rawValue, percent, output.isDry ? "yes" : "no");
  }
  return output;
}
