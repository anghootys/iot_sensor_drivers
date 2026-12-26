#include "LcdDriver.h"

#include <new>

namespace {

// Every GPIO the sketch names must be a real pin; the optional lines
// (rwPin, backlightPin) may additionally be left at -1.
bool validGpio(int pin) {
  return pin >= 0 && pin <= 255;
}

bool validOptionalGpio(int pin) {
  return pin == -1 || validGpio(pin);
}

}  // namespace

// -------------------- Setup --------------------

DriverStatus LcdDriver::begin(const LcdConfig& config) {
  delete lcd_;
  lcd_ = nullptr;
  initialized_ = false;
  config_ = config;

  if (!validGpio(config_.rsPin) || !validGpio(config_.enablePin) ||
      !validGpio(config_.d4Pin) || !validGpio(config_.d5Pin) ||
      !validGpio(config_.d6Pin) || !validGpio(config_.d7Pin) ||
      !validOptionalGpio(config_.rwPin) ||
      !validOptionalGpio(config_.backlightPin) ||
      config_.columns == 0 || config_.columns > 40 ||
      (config_.rows != 1 && config_.rows != 2 && config_.rows != 4)) {
    if (config_.debug) Serial.println("[LCD] Invalid configuration");
    return DriverStatus::InvalidConfig;
  }

  // The library's constructors take pin numbers directly, so pick the
  // variant that matches the wiring and allocate it like Dht11Driver
  // allocates its sensor object.
  if (config_.rwPin >= 0) {
    lcd_ = new (std::nothrow) LiquidCrystal(
        static_cast<uint8_t>(config_.rsPin),
        static_cast<uint8_t>(config_.rwPin),
        static_cast<uint8_t>(config_.enablePin),
        static_cast<uint8_t>(config_.d4Pin),
        static_cast<uint8_t>(config_.d5Pin),
        static_cast<uint8_t>(config_.d6Pin),
        static_cast<uint8_t>(config_.d7Pin));
  } else {
    lcd_ = new (std::nothrow) LiquidCrystal(
        static_cast<uint8_t>(config_.rsPin),
        static_cast<uint8_t>(config_.enablePin),
        static_cast<uint8_t>(config_.d4Pin),
        static_cast<uint8_t>(config_.d5Pin),
        static_cast<uint8_t>(config_.d6Pin),
        static_cast<uint8_t>(config_.d7Pin));
  }
  if (!lcd_) {
    if (config_.debug) Serial.println("[LCD] Could not allocate the display object");
    return DriverStatus::ReadError;
  }

  // begin() sets up every pin, selects the line count and leaves the
  // display on with the cursor hidden at home.
  lcd_->begin(config_.columns, config_.rows);

  if (config_.backlightPin >= 0) {
    pinMode(config_.backlightPin, OUTPUT);
  }
  backlightOn_ = config_.backlight;
  if (config_.backlightPin >= 0) {
    digitalWrite(config_.backlightPin,
                 backlightOn_ == config_.backlightActiveHigh ? HIGH : LOW);
  }

  cursorColumn_ = 0;
  cursorRow_ = 0;
  initialized_ = true;
  if (config_.debug) {
    Serial.printf("[LCD] Initialized %ux%u display on RS %d, E %d, D4-D7 "
                  "%d/%d/%d/%d\n",
                  static_cast<unsigned int>(config_.columns),
                  static_cast<unsigned int>(config_.rows),
                  config_.rsPin, config_.enablePin,
                  config_.d4Pin, config_.d5Pin, config_.d6Pin, config_.d7Pin);
  }
  return DriverStatus::Ok;
}

LcdDriver::~LcdDriver() {
  delete lcd_;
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
  lcd_->clear();
  cursorColumn_ = 0;
  cursorRow_ = 0;
  if (config_.debug) Serial.println("[LCD] Cleared");
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::home() {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  lcd_->home();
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
  lcd_->setCursor(column, row);
  cursorColumn_ = column;
  cursorRow_ = row;
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setBacklight(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  backlightOn_ = on;
  if (config_.backlightPin >= 0) {
    digitalWrite(config_.backlightPin,
                 on == config_.backlightActiveHigh ? HIGH : LOW);
  } else if (config_.debug) {
    Serial.println("[LCD] No backlight pin configured; state tracked only");
  }
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setDisplay(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (on) {
    lcd_->display();
  } else {
    lcd_->noDisplay();
  }
  if (config_.debug) Serial.printf("[LCD] Display: %s\n", on ? "on" : "off");
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setCursorVisible(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (on) {
    lcd_->cursor();
  } else {
    lcd_->noCursor();
  }
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::setCursorBlink(bool on) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (on) {
    lcd_->blink();
  } else {
    lcd_->noBlink();
  }
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::createChar(uint8_t index, const uint8_t glyph[8]) {
  if (!initialized_) return makeOutput_(DriverStatus::NotInitialized);
  if (index > 7 || glyph == nullptr) return makeOutput_(DriverStatus::InvalidConfig);

  // The library takes a mutable array, so copy the glyph out of the
  // sketch's (possibly const) buffer first.
  uint8_t glyphRows[8];
  for (uint8_t i = 0; i < 8; ++i) glyphRows[i] = glyph[i];
  lcd_->createChar(index, glyphRows);

  // Writing the glyph leaves the controller pointing at character memory;
  // put the cursor back where the sketch expects the next print to land.
  lcd_->setCursor(cursorColumn_, cursorRow_);
  if (config_.debug) {
    Serial.printf("[LCD] Custom character %u defined\n",
                  static_cast<unsigned int>(index));
  }
  return makeOutput_(DriverStatus::Ok);
}

LcdOutput LcdDriver::read() const {
  return makeOutput_(initialized_ ? DriverStatus::Ok
                                  : DriverStatus::NotInitialized);
}

// -------------------- Character routing --------------------

bool LcdDriver::writeData_(uint8_t value) {
  // Wrap to the start of the next row when a row is full; stop at the
  // last cell of the last row and let the caller report the truncation.
  // (Left alone, the library keeps writing into hidden DDRAM.)
  if (cursorColumn_ >= config_.columns) {
    if (cursorRow_ + 1 >= config_.rows) return false;
    cursorColumn_ = 0;
    ++cursorRow_;
    lcd_->setCursor(cursorColumn_, cursorRow_);
  }
  lcd_->write(value);
  ++cursorColumn_;
  return true;
}

bool LcdDriver::writeChar_(char value) {
  if (value == '\n') {
    if (cursorRow_ + 1 >= config_.rows) return true;  // Stay put on the last row.
    cursorColumn_ = 0;
    ++cursorRow_;
    lcd_->setCursor(cursorColumn_, cursorRow_);
    return true;
  }
  return writeData_(static_cast<uint8_t>(value));
}

LcdOutput LcdDriver::makeOutput_(DriverStatus status) const {
  LcdOutput output;
  output.status = status;
  output.cursorColumn = cursorColumn_;
  output.cursorRow = cursorRow_;
  output.backlightOn = backlightOn_;
  return output;
}
