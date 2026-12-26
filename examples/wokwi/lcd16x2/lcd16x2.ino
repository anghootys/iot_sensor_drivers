#include "LcdDriver.h" // Wokwi LCD1602 in I2C mode (PCF8574 backpack).

LcdDriver lcd;

// One of the eight redefinable 5x8 characters: a little heart. It becomes
// character code 1, written with lcd.write(1).
const uint8_t kHeart[8] = {
    0b00000, 0b01010, 0b11111, 0b11111, 0b01110, 0b00100, 0b00000, 0b00000};

void setup() {
  Serial.begin(115200);

  LcdConfig config;
  config.i2cAddress = 0x27; // Wokwi's I2C LCD1602 listens at 0x27.
  config.debug = true;
  DriverStatus status = lcd.begin(config);
  Serial.printf("LCD setup: %s\n", driverStatusToString(status));

  lcd.createChar(1, kHeart);
  lcd.print("IoT drivers");
  lcd.setCursor(0, 1);
  lcd.write(1);
  lcd.print(" 16x2 over I2C");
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
