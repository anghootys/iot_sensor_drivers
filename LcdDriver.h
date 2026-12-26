#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H

#include "DriverCommon.h"

// Configuration for an HD44780 character LCD wired through a PCF8574 I2C
// backpack, as found on the common "LCD1602" modules. The defaults match
// the typical 16x2 board at address 0x27; 20x4 boards work by changing
// columns and rows.
struct LcdConfig {
  uint8_t i2cAddress = 0x27;  // PCF8574 backpacks use 0x27 or 0x3F.
  uint8_t columns = 16;       // Visible columns, 1-40.
  uint8_t rows = 2;           // Visible rows: 1, 2 or 4.
  int sdaPin = -1;            // -1 keeps the board's default SDA pin.
  int sclPin = -1;            // -1 keeps the board's default SCL pin.
  bool initializeWire = true; // Set false if the sketch already ran Wire.begin().
  bool backlight = true;      // Initial backlight state.
  bool debug = false;         // Print labeled diagnostics.
};

// Snapshot of the display state, returned by read() and by every write.
struct LcdOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  uint8_t cursorColumn = 0;   // Where the next character will be placed.
  uint8_t cursorRow = 0;
  bool backlightOn = false;
};

// Drives a 16x2 (or 20x4) character LCD with the same begin()/read()
// pattern as the sensor drivers. The HD44780 4-bit protocol runs over
// Wire, so no external LiquidCrystal library is needed.
//
// begin() probes the I2C address, runs the controller's power-up sequence
// and leaves the display cleared with the cursor at home. Text and number
// printing goes through print(); every write reports WriteError when the
// display stops acknowledging transfers, and content is truncated (also
// reported as WriteError) when it runs past the last cell of the display.
class LcdDriver {
 public:
  LcdDriver() = default;
  LcdDriver(const LcdDriver&) = delete;
  LcdDriver& operator=(const LcdDriver&) = delete;

  // Brings the display up. Returns InvalidConfig for impossible geometry
  // (zero columns, or rows other than 1, 2 or 4), ReadError when no device
  // answers at i2cAddress, and Ok once the display is ready.
  DriverStatus begin(const LcdConfig& config);

  // Writes text at the current cursor position. Newlines move to the start
  // of the next row; a full row wraps to the next one.
  LcdOutput print(const char* text);
  LcdOutput print(const String& text);
  LcdOutput print(char value);
  LcdOutput print(int value);
  LcdOutput print(long value);
  LcdOutput print(float value, uint8_t decimals = 2);

  // Writes one raw byte, such as the index of a custom character made
  // with createChar().
  LcdOutput write(uint8_t value);

  // Erases everything and moves the cursor home.
  LcdOutput clear();
  // Moves the cursor home without erasing.
  LcdOutput home();
  // Places the cursor; the position must be inside the visible area.
  LcdOutput setCursor(uint8_t column, uint8_t row);

  // The backlight bit rides along with every transfer; these return
  // WriteError when the display stopped acknowledging.
  LcdOutput setBacklight(bool on);
  // Blanks the characters without erasing them; setDisplay(true) brings
  // the content back.
  LcdOutput setDisplay(bool on);
  LcdOutput setCursorVisible(bool on);
  LcdOutput setCursorBlink(bool on);

  // Redefines one of the eight custom 5x8 characters (index 0-7). Each of
  // the 8 rows of `glyph` holds the 5 lit pixels in its low bits.
  LcdOutput createChar(uint8_t index, const uint8_t glyph[8]);

  // Snapshot of the display state; never touches the I2C bus.
  LcdOutput read() const;

 private:
  LcdConfig config_;
  bool initialized_ = false;

  // Controller state, tracked so the driver can rebuild control bytes and
  // keep the cursor position across writes.
  bool backlightOn_ = true;
  bool displayOn_ = true;
  bool cursorVisible_ = false;
  bool cursorBlink_ = false;
  uint8_t cursorColumn_ = 0;
  uint8_t cursorRow_ = 0;

  // Low-level PCF8574 and HD44780 helpers; they return false when the
  // I2C transfer was not acknowledged.
  bool transmit_(uint8_t bits);
  bool write4Bits_(uint8_t nibble, bool rs);
  bool writeByte_(uint8_t value, bool rs);
  bool sendCommand_(uint8_t command);
  bool sendData_(uint8_t value);
  bool writeData_(uint8_t value);
  bool writeChar_(char value);
  bool moveCursorTo_(uint8_t column, uint8_t row);
  bool applyDisplayControl_();
  uint8_t rowAddress_(uint8_t row) const;
  LcdOutput makeOutput_(DriverStatus status) const;
};

#endif
