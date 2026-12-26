#include "RfidDriver.h"

#include <SPI.h>
#include <stdio.h>

DriverStatus RfidDriver::begin(const RfidConfig& config) {
  initialized_ = false;
  debug_ = config.debug;
  if (config.selectPin < 0 || config.selectPin > 255 || config.resetPin < 0 ||
      config.resetPin > 255 || (config.initializeSpi &&
      (config.sckPin < 0 || config.misoPin < 0 || config.mosiPin < 0))) {
    if (debug_) Serial.println("[RFID] Invalid configuration");
    return DriverStatus::InvalidConfig;
  }

  if (config.initializeSpi) {
    SPI.begin(config.sckPin, config.misoPin, config.mosiPin, config.selectPin);
  }
  reader_.PCD_Init(static_cast<uint8_t>(config.selectPin),
                   static_cast<uint8_t>(config.resetPin));
  // 0x00 and 0xFF usually indicate an absent or unresponsive reader on SPI.
  const uint8_t version = reader_.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {
    if (debug_) Serial.println("[RFID] Reader not responding; check wiring and power");
    return DriverStatus::ReadError;
  }
  initialized_ = true;
  if (debug_) Serial.printf("[RFID] Initialized (firmware: 0x%02X)\n", version);
  return DriverStatus::Ok;
}

RfidOutput RfidDriver::read() {
  RfidOutput output;
  if (!initialized_) return output;
  if (!reader_.PICC_IsNewCardPresent()) {
    output.status = DriverStatus::NoData;
    return output;
  }
  if (!reader_.PICC_ReadCardSerial()) {
    output.status = DriverStatus::ReadError;
    if (debug_) Serial.println("[RFID] Could not read card UID");
    return output;
  }
  if (reader_.uid.size == 0 || reader_.uid.size > sizeof(output.uid)) {
    reader_.PICC_HaltA();
    output.status = DriverStatus::ReadError;
    if (debug_) Serial.println("[RFID] Invalid UID length");
    return output;
  }

  output.status = DriverStatus::Ok;
  output.cardDetected = true;
  output.uidLength = reader_.uid.size;
  for (uint8_t i = 0; i < output.uidLength; ++i) {
    output.uid[i] = reader_.uid.uidByte[i];
    // Each byte takes two characters plus a separator (or the final NUL).
    const size_t offset = i == 0 ? 0 : i * 3 - 1;
    snprintf(output.uidText + offset, sizeof(output.uidText) - offset,
             i == 0 ? "%02X" : " %02X", output.uid[i]);
  }
  reader_.PICC_HaltA();
  if (debug_) Serial.printf("[RFID] Card UID: %s\n", output.uidText);
  return output;
}
