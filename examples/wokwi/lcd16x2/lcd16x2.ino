#include "LcdDriver.h" // Wokwi LCD1602 in parallel mode via LiquidCrystal.

LcdDriver lcd;

// One of the eight redefinable 5x8 characters: a little heart. It becomes
// character code 1, written with lcd.write(1).
const uint8_t kHeart[8] = {
    0b00000, 0b01010, 0b11111, 0b11111, 0b01110, 0b00100, 0b00000, 0b00000};

void setup() {
  Serial.begin(115200);

  LcdConfig config;
  // Standard 16-pin parallel wiring in 4-bit mode; RW goes to ground and
  // the diagram's potentiometer feeds the contrast pin (V0).
  config.rsPin = 25;
  config.enablePin = 26;
  config.d4Pin = 27;
  config.d5Pin = 14;
  config.d6Pin = 32;
  config.d7Pin = 33;
  config.debug = true;
  DriverStatus status = lcd.begin(config);
  Serial.printf("LCD setup: %s\n", driverStatusToString(status));

  lcd.createChar(1, kHeart);
  lcd.print("IoT drivers");
  lcd.setCursor(0, 1);
  lcd.write(1);
  lcd.print(" 16x2 LiquidCrystal");
}

void loop() {
  static unsigned long lastUpdateMs = 0;
  static long seconds = 0;
  if (millis() - lastUpdateMs >= 1000UL) {
    lastUpdateMs = millis();
    ++seconds;

    // The uptime grows into the second line's padding space, so keep it
    // to a fixed width on the first line.
    lcd.setCursor(10, 0);
    lcd.print(seconds);
    lcd.print("s  ");
  }
}
