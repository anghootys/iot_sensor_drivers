#ifndef DRIVER_COMMON_H
#define DRIVER_COMMON_H

#include <Arduino.h>

// Every driver returns a status alongside its device-specific output.
enum class DriverStatus {
  Ok,
  NotInitialized,
  InvalidConfig,
  NoData,
  ReadError
};

inline const char* driverStatusToString(DriverStatus status) {
  switch (status) {
    case DriverStatus::Ok: return "OK";
    case DriverStatus::NotInitialized: return "Not initialized";
    case DriverStatus::InvalidConfig: return "Invalid configuration";
    case DriverStatus::NoData: return "No new data";
    case DriverStatus::ReadError: return "Read error";
    default: return "Unknown status";
  }
}

#endif
