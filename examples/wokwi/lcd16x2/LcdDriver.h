// Character LCD driver for standard 16-pin HD44780 modules (16x2 by
// default, 20x4 also works), wired in 4-bit parallel mode. The HD44780
// handling is done by the standard LiquidCrystal library; this driver
// adds the repository's begin()/read() pattern on top, tracks the cursor
// so prints can soft-wrap and newline across rows, and reports a
// WriteError instead of writing past the last visible cell.
//
// Wiring: RS, E and D4-D7 to GPIOs, RW to ground (or an optional rwPin),
// D0-D3 left unconnected. Contrast needs the usual potentiometer or
// divider on V0; the backlight LED (pins A/K) can be wired to 3.3 V
// directly or switched through an optional backlightPin.
#ifndef LCD_DRIVER_H
#define LCD_DRIVER_H

#include "DriverCommon.h"
#include <LiquidCrystal.h>

struct LcdConfig {
  int rsPin = -1;      // Register select line.
  int enablePin = -1;  // Enable strobe line.
  int d4Pin = -1;      // Four data lines (4-bit mode; D0-D3 stay unconnected).
  int d5Pin = -1;
  int d6Pin = -1;
  int d7Pin = -1;
  int rwPin = -1;              // Read/write line; -1 when RW is wired to ground.
  int backlightPin = -1;       // GPIO driving the backlight LED, or -1 for none.
  bool backlightActiveHigh = true;  // Set false for inverted backlight circuits.
  bool backlight = true;       // Initial backlight state when a pin is configured.
  uint8_t columns = 16;        // Visible columns, 1-40.
  uint8_t rows = 2;            // Visible rows: 1, 2 or 4.
  bool debug = false;          // Print labeled diagnostics.
};

// Snapshot of the driver state, returned by read() and by every write.
struct LcdOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  uint8_t cursorColumn = 0;   // Where the next character will be placed.
  uint8_t cursorRow = 0;
  bool backlightOn = false;
};

// Drives a 16x2 (or 20x4) character LCD with the same begin()/read()
// pattern as the sensor drivers, using the standard LiquidCrystal library
// for the low-level protocol.
//
// begin() configures the pins and leaves the display cleared with the
// cursor at home. Text and number printing goes through print(); the
// driver tracks the cursor itself, so a full row wraps onto the next one
// and content that would run past the last visible cell is reported as
// WriteError rather than written somewhere invisible.
class LcdDriver {
 public:
  LcdDriver() = default;
  ~LcdDriver();
  LcdDriver(const LcdDriver&) = delete;
  LcdDriver& operator=(const LcdDriver&) = delete;

  // Configures the pins and brings the display up. Returns InvalidConfig
  // for missing pins or impossible geometry (zero columns, or rows other
  // than 1, 2 or 4). Unlike the sensor drivers there is no device probe
  // on a parallel bus, so Ok means the configuration and pin setup
  // succeeded; verify the wiring once with a known-good sketch.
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

  // Switches the backlight GPIO. Without backlightPin the state is only
  // remembered for read(); the LED itself stays however it is wired.
  LcdOutput setBacklight(bool on);
  // Blanks the characters without erasing them; setDisplay(true) brings
  // the content back.
  LcdOutput setDisplay(bool on);
  LcdOutput setCursorVisible(bool on);
  LcdOutput setCursorBlink(bool on);

  // Redefines one of the eight custom 5x8 characters (index 0-7). Each of
  // the 8 rows of `glyph` holds the 5 lit pixels in its low bits. The
  // cursor is restored afterwards, because the library leaves the
  // controller pointing at character memory.
  LcdOutput createChar(uint8_t index, const uint8_t glyph[8]);

  // Snapshot of the driver state; does not touch the bus.
  LcdOutput read() const;

 private:
  LcdConfig config_;
  LiquidCrystal* lcd_ = nullptr;
  bool initialized_ = false;

  // The library has no cursor query, so the position is tracked here and
  // used to implement wrap and newline behavior.
  bool backlightOn_ = true;
  uint8_t cursorColumn_ = 0;
  uint8_t cursorRow_ = 0;

  bool writeData_(uint8_t value);
  bool writeChar_(char value);
  LcdOutput makeOutput_(DriverStatus status) const;
};

#endif
