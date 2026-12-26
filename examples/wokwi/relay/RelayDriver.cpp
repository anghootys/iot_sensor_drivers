#include "RelayDriver.h"

DriverStatus RelayDriver::begin(const RelayConfig& config) {
  initialized_ = false;
  config_ = config;
  if (config.pin < 0 || config.pin > 255) {
    if (config.debug) Serial.println("[Relay] Invalid GPIO pin");
    return DriverStatus::InvalidConfig;
  }
  isOn_ = config.initialOn;
  // Set the output latch before enabling the output to reduce switching glitches.
  digitalWrite(config.pin, isOn_ == config.activeHigh ? HIGH : LOW);
  pinMode(config.pin, OUTPUT);
  initialized_ = true;
  if (config.debug) Serial.printf("[Relay] Initialized: %s\n", isOn_ ? "on" : "off");
  return DriverStatus::Ok;
}

RelayOutput RelayDriver::read() const {
  RelayOutput output;
  if (!initialized_) return output;
  output.status = DriverStatus::Ok;
  output.isOn = isOn_;
  return output;
}

RelayOutput RelayDriver::set(bool on) {
  if (!initialized_) return RelayOutput{};
  digitalWrite(config_.pin, on == config_.activeHigh ? HIGH : LOW);
  isOn_ = on;
  if (config_.debug) Serial.printf("[Relay] Set: %s\n", on ? "on" : "off");
  return read();
}

RelayOutput RelayDriver::on() { return set(true); }
RelayOutput RelayDriver::off() { return set(false); }
