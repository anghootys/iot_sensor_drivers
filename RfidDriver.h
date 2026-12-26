#ifndef RFID_DRIVER_H
#define RFID_DRIVER_H

#include "DriverCommon.h"
#include <MFRC522.h>

// Pin defaults are for a classic ESP32 using its default VSPI pins.
struct RfidConfig {
  int selectPin = 5;
  int resetPin = 22;
  int sckPin = 18;
  int misoPin = 19;
  int mosiPin = 23;
  bool initializeSpi = true; // Set false if the application already initialized SPI.
  bool debug = false;
};

struct RfidOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  bool cardDetected = false;
  uint8_t uidLength = 0;
  uint8_t uid[10] = {};        // Binary UID, up to 10 bytes.
  char uidText[30] = {};       // Uppercase hex, e.g. "04 A1 B2 C3".
};

class RfidDriver {
 public:
  DriverStatus begin(const RfidConfig& config);
  // Reports a newly detected card once; remove it before presenting it again.
  RfidOutput read();

 private:
  MFRC522 reader_{0, 0};
  bool initialized_ = false;
  bool debug_ = false;
};

#endif
