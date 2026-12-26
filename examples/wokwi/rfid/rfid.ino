#include "RfidDriver.h" // Wokwi MFRC522 reader.

RfidDriver cardReader;

void setup() {
  Serial.begin(115200);

  RfidConfig config; // SS 5, RST 22, SCK 18, MISO 19, MOSI 23.
  config.debug = true;
  DriverStatus status = cardReader.begin(config);
  Serial.printf("RFID setup: %s\n", driverStatusToString(status));
  if (status == DriverStatus::Ok) Serial.println("Tap a card on the reader.");
}

void loop() {
  RfidOutput card = cardReader.read();
  if (card.status == DriverStatus::Ok && card.cardDetected) {
    Serial.printf("Card UID: %s (%u bytes)\n", card.uidText, card.uidLength);
  } else if (card.status == DriverStatus::ReadError) {
    Serial.println("Card read failed");
  }
  delay(10); // Keep polling quickly enough to catch a brief tap.
}
