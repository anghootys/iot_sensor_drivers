#ifndef DRIVER_COMMON_H
#define DRIVER_COMMON_H

#include <Arduino.h>

// Every driver reports the outcome of its last operation with a single
// DriverStatus value, so a sketch can treat all drivers the same way:
//
//   Ok             - the operation succeeded and the output fields are valid.
//   NotInitialized - begin() has not been called yet, or it did not succeed.
//   InvalidConfig  - the configuration given to begin() failed validation.
//   NoData         - the device has nothing new to report (e.g. no card present).
//   ReadError      - the device could not be read or did not respond.
//   WriteError     - the device could not be written to (e.g. a display or
//                    relay stopped acknowledging transfers).
//
// Check for Ok before trusting any other field of an output struct.
enum class DriverStatus {
  Ok,
  NotInitialized,
  InvalidConfig,
  NoData,
  ReadError,
  WriteError
};

// Returns short, printable text for a status, e.g. for Serial diagnostics.
inline const char* driverStatusToString(DriverStatus status) {
  switch (status) {
    case DriverStatus::Ok: return "OK";
    case DriverStatus::NotInitialized: return "Not initialized";
    case DriverStatus::InvalidConfig: return "Invalid configuration";
    case DriverStatus::NoData: return "No new data";
    case DriverStatus::ReadError: return "Read error";
    case DriverStatus::WriteError: return "Write error";
    default: return "Unknown status";
  }
}

#endif
