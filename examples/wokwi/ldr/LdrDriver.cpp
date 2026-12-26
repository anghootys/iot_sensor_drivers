#include "LdrDriver.h"

DriverStatus LdrDriver::begin(const LdrConfig& config) {
  initialized_ = false;
  config_ = config;
  if (config.pin < 0 || config.pin > 255 || config.brightnessThreshold < 0) {
    if (config.debug) Serial.println("[LDR] Invalid configuration");
    return DriverStatus::InvalidConfig;
  }
  pinMode(config.pin, INPUT);
  initialized_ = true;
  if (config.debug) Serial.println("[LDR] Initialized");
  return DriverStatus::Ok;
}

LdrOutput LdrDriver::read() {
  LdrOutput output;
  if (!initialized_) return output;
  output.rawValue = analogRead(config_.pin);
  output.isDay = config_.brighterWhenHigher
                     ? output.rawValue >= config_.brightnessThreshold
                     : output.rawValue <= config_.brightnessThreshold;
  output.status = DriverStatus::Ok;
  if (config_.debug) {
    Serial.printf("[LDR] Raw: %d, light: %s\n", output.rawValue,
                  output.isDay ? "day" : "night");
  }
  return output;
}
