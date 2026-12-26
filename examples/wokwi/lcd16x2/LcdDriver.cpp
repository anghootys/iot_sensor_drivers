#include "LcdDriver.h"

#include <Wire.h>

namespace {

// Standard PCF8574 backpack wiring: P0-P2 drive the HD44780 control lines
// and P4-P7 drive the 4-bit data bus. P3 switches the backlight LED.
constexpr uint8_t kPinRS = 0x01;
constexpr uint8_t kPinRW = 0x02;  // Held low; the driver only writes.
constexpr uint8_t kPinEN = 0x04;
constexpr uint8_t kPinBacklight = 0x08;

// HD44780 command bytes.
constexpr uint8_t kCommandClear = 0x01;
constexpr uint8_t kCommandHome = 0x02;
constexpr uint8_t kCommandEntryMode = 0x06;  // Increment, no display shift.
constexpr uint8_t kCommandDisplayControl = 0x08;
constexpr uint8_t kCommandDdramAddress = 0x80;
constexpr uint8_t kCommandCgramAddress = 0x40;

// The display control byte turns these bits on top of kCommandDisplayControl.
constexpr uint8_t kBitDisplayOn = 0x04;
constexpr uint8_t kBitCursorOn = 0x02;
constexpr uint8_t kBitBlinkOn = 0x01;

}  // namespace

// -------------------- Setup --------------------

DriverStatus LcdDriver::begin(const LcdConfig& config) {
  initialized_ = false;
  config_ = config;

  if (config_.columns == 0 || config_.columns > 40 ||
      (config_.rows != 1 && config_.rows != 2 && config_.rows != 4) ||
      config_.i2cAddress == 0) {
    if (config_.debug) Serial.println("[LCD] Invalid configuration");
    return DriverStatus::InvalidConfig;
  }

  if (config_.initializeWire) {
    Wire.begin(config_.sdaPin, config_.sclPin);
  }

  backlightOn_ = config_.backlight;
  displayOn_ = true;
  cursorVisible_ = false;
  cursorBlink_ = false;
  cursorColumn_ = 0;
  cursorRow_ = 0;

  // Probe the backpack before touching the display controller, so an
  // unwired module or a wrong address reports a clean failure.
  if (!transmit_(backlightOn_ ? kPinBacklight : 0)) {
    if (config_.debug) {
      Serial.printf("[LCD] No device responded at address 0x%02X; check\n"
                    "      wiring and the backpack address\n",
                    static_cast<unsigned int>(config_.i2cAddress));
    }
    return DriverStatus::ReadError;
  }

  // HD44780 power-up sequence with the datasheet delays: after >40 ms of
  // stable power, latch the 0x3 wake-up nibble three times (the controller
  // still expects an 8-bit interface here, so these are single 4-bit
  // latches, not full bytes), then select the 4-bit interface.
  delay(50);
  write4Bits_(0x30, false);
  delayMicroseconds(4500);
  write4Bits_(0x30, false);
  delayMicroseconds(150);
  write4Bits_(0x30, false);
  delayMicroseconds(150);
  write4Bits_(0x20, false);  // Select the 4-bit interface.
  // Function set: 4-bit data, 5x8 font, and two internal lines for every
  // display with more than one row (4-line panels are internally 2x40).
  sendCommand_(0x20 | (config_.rows > 1 ? 0x08 : 0x00));
  sendCommand_(0x08);       // Display off while setting up.
  sendCommand_(kCommandClear);
  delayMicroseconds(2000);  // Clear and home need 1.52 ms to finish.
  sendCommand_(kCommandEntryMode);
  sendCommand_(0x0C);       // Display on, cursor off, blink off.

  initialized_ = true;
  if (config_.debug) {
    Serial.printf("[LCD] Initialized %ux%u display at address 0x%02X\n",
                  static_cast<unsigned int>(config_.columns),
                  static_cast<unsigned int>(config_.rows),
                  static_cast<unsigned int>(config_.i2cAddress));
  }
  return DriverStatus::Ok;
}

// -------------------- Printing --------------------

LcdOutput LcdDriver::print(const char* text) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (text == nullptr) return makeOutput_(DriverStatus::InvalidConfig);

  DriverStatus status = DriverStatus::Ok;
  for (const char* c = text; *c != '\0'; ++c) {
    if (!writeChar_(*c)) {
      status = DriverStatus::WriteError;
      break;
    }
  }
  if (config_.debug && status == DriverStatus::Ok) {
    Serial.printf("[LCD] Printed \"%s\", cursor at %u,%u\n", text,
                  static_cast<unsigned int>(cursorRow_),
                  static_cast<unsigned int>(cursorColumn_));
  }
  return makeOutput_(status);
}

LcdOutput LcdDriver::print(const String& text) { return print(text.c_str()); }

LcdOutput LcdDriver::print(char value) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  return makeOutput_(writeChar_(value) ? DriverStatus::Ok
                                       : DriverStatus::WriteError);
}

LcdOutput LcdDriver::print(int value) {
  char buffer[12];  // Sign plus 10 digits plus the terminator.
  snprintf(buffer, sizeof(buffer), "%d", value);
  return print(buffer);
}

LcdOutput LcdDriver::print(long value) {
  char buffer[21];  // Sign plus 20 digits plus the terminator.
  snprintf(buffer, sizeof(buffer), "%ld", value);
  return print(buffer);
}

LcdOutput LcdDriver::print(float value, uint8_t decimals) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%.*f", static_cast<int>(decimals),
           static_cast<double>(value));
  return print(buffer);
}

LcdOutput LcdDriver::write(uint8_t value) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  return makeOutput_(writeData_(value) ? DriverStatus::Ok
                                       : DriverStatus::WriteError);
}

// -------------------- Cursor and display control --------------------

LcdOutput LcdDriver::clear() {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (!sendCommand_(kCommandClear)) return makeOutput_(DriverStatus::WriteError);
  delayMicroseconds(2000);  // Clear needs 1.52 ms to finish.
  cursorColumn_ = 0;
  cursorRow_ = 0;
  if (config_.debug) Serial.println("[LCD] Cleared");
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::home() {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (!sendCommand_(kCommandHome)) return makeOutput_(DriverStatus::WriteError);
  delayMicroseconds(2000);  // Home needs 1.52 ms to finish.
  cursorColumn_ = 0;
  cursorRow_ = 0;
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setCursor(uint8_t column, uint8_t row) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (column >= config_.columns || row >= config_.rows) {
    if (config_.debug) {
      Serial.printf("[LCD] Cursor position %u,%u is outside the %ux%u display\n",
                    static_cast<unsigned int>(column),
                    static_cast<unsigned int>(row),
                    static_cast<unsigned int>(config_.columns),
                    static_cast<unsigned int>(config_.rows));
    }
    return makeOutput_(DriverStatus::InvalidConfig);
  }
  if (!moveCursorTo_(column, row)) return makeOutput_(DriverStatus::WriteError);
  cursorColumn_ = column;
  cursorRow_ = row;
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setBacklight(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  backlightOn_ = on;
  // The backlight bit rides along with every transfer, so refresh the
  // display control byte to push the new state out.
  if (!applyDisplayControl_()) return makeOutput_(DriverStatus::WriteError);
  if (config_.debug) Serial.printf("[LCD] Backlight: %s\n", on ? "on" : "off");
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setDisplay(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  displayOn_ = on;
  if (!applyDisplayControl_()) return makeOutput_(DriverStatus::WriteError);
  if (config_.debug) Serial.printf("[LCD] Display: %s\n", on ? "on" : "off");
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setCursorVisible(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  cursorVisible_ = on;
  if (!applyDisplayControl_()) return makeOutput_(DriverStatus::WriteError);
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setCursorBlink(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  cursorBlink_ = on;
  if (!applyDisplayControl_()) return makeOutput_(DriverStatus::WriteError);
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::createChar(uint8_t index, const uint8_t glyph[8]) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (index > 7 || glyph == nullptr) return makeOutput_(DriverStatus::InvalidConfig);

  // Writing to CGRAM moves the address counter, so remember the cursor
  // and put it back when the glyph is complete.
  const uint8_t column = cursorColumn_;
  const uint8_t row = cursorRow_;
  if (!sendCommand_(kCommandCgramAddress | (index << 3))) {
    return makeOutput_(DriverStatus::WriteError);
  }
  bool ok = true;
  for (uint8_t i = 0; i < 8; ++i) {
    if (!sendData_(glyph[i])) {
      ok = false;
      break;
    }
  }
  if (ok) ok = moveCursorTo_(column, row);
  return makeOutput_(ok ? DriverStatus::Ok : DriverStatus::WriteError);
}

LcdOutput LcdDriver::read() const {
  return makeOutput_(initialized_ ? DriverStatus::Ok
                                  : DriverStatus::NotInitialized);
}

// -------------------- Low-level helpers --------------------

bool LcdDriver::transmit_(uint8_t bits) {
  Wire.beginTransmission(config_.i2cAddress);
  Wire.write(bits);
  return Wire.endTransmission() == 0;
}

bool LcdDriver::write4Bits_(uint8_t nibble, bool rs) {
  // Move one 4-bit nibble, already placed in the high bits, and latch it
  // with one falling edge of E. The RS and backlight bits travel in the
  // same backpack byte alongside the data nibble.
  const uint8_t base =
      (nibble & 0xF0) | (rs ? kPinRS : 0) | (backlightOn_ ? kPinBacklight : 0);
  if (!transmit_(base | kPinEN)) return false;
  return transmit_(base & ~kPinEN);
}

bool LcdDriver::writeByte_(uint8_t value, bool rs) {
  return write4Bits_(value & 0xF0, rs) &&
         write4Bits_(static_cast<uint8_t>(value << 4), rs);
}

bool LcdDriver::sendCommand_(uint8_t command) {
  return writeByte_(command, false);
}

bool LcdDriver::sendData_(uint8_t value) { return writeByte_(value, true); }

bool LcdDriver::writeData_(uint8_t value) {
  // Wrap to the start of the next row when a row is full; stop at the
  // last cell of the last row and let the caller report the truncation.
  if (cursorColumn_ >= config_.columns) {
    if (cursorRow_ + 1 >= config_.rows) return false;
    cursorColumn_ = 0;
    ++cursorRow_;
    if (!moveCursorTo_(cursorColumn_, cursorRow_)) return false;
  }
  if (!sendData_(value)) return false;
  ++cursorColumn_;
  return true;
}

bool LcdDriver::writeChar_(char value) {
  if (value == '\n') {
    if (cursorRow_ + 1 >= config_.rows) return true;  // Stay put on the last row.
    cursorColumn_ = 0;
    ++cursorRow_;
    return moveCursorTo_(cursorColumn_, cursorRow_);
  }
  return writeData_(static_cast<uint8_t>(value));
}

bool LcdDriver::moveCursorTo_(uint8_t column, uint8_t row) {
  return sendCommand_(kCommandDdramAddress | (rowAddress_(row) + column));
}

bool LcdDriver::applyDisplayControl_() {
  const uint8_t control = static_cast<uint8_t>(
      kCommandDisplayControl | (displayOn_ ? kBitDisplayOn : 0) |
      (cursorVisible_ ? kBitCursorOn : 0) | (cursorBlink_ ? kBitBlinkOn : 0));
  return sendCommand_(control);
}

uint8_t LcdDriver::rowAddress_(uint8_t row) const {
  // Row 0 starts at 0x00 and row 1 at 0x40 on every HD44780. Four-line
  // displays continue row 2 right after row 0 and row 3 after row 1 in
  // DDRAM, so their offset is the visible width.
  if (row == 0) return 0x00;
  if (row == 1) return 0x40;
  return static_cast<uint8_t>(config_.columns + (row - 2) * 0x40);
}

LcdOutput LcdDriver::makeOutput_(DriverStatus status) const {
  LcdOutput output;
  output.status = status;
  output.cursorColumn = cursorColumn_;
  output.cursorRow = cursorRow_;
  output.backlightOn = backlightOn_;
  return output;
}
