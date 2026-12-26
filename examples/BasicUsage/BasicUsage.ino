#include "Dht11Driver.h"
#include "SoilMoistureDriver.h"
#include "LdrDriver.h"
#include "RfidDriver.h"
#include "RelayDriver.h"
#include "LcdDriver.h"

Dht11Driver dht;
SoilMoistureDriver soil;
LdrDriver ldr;
RfidDriver rfid;
RelayDriver relay;
LcdDriver lcd;

void reportSetup(const char* name, DriverStatus status) {
  Serial.printf("%s setup: %s\n", name, driverStatusToString(status));
}

void setup() {
  Serial.begin(115200); // Start Serial before enabling any driver's debug output.

  Dht11Config dhtConfig;
  dhtConfig.pin = 27;
  dhtConfig.debug = true;
  reportSetup("DHT11", dht.begin(dhtConfig));

  SoilMoistureConfig soilConfig;
  soilConfig.pin = 34;
  // Replace these example values with readings from your own sensor.
  soilConfig.dryRaw = 3000;
  soilConfig.wetRaw = 1200;
  soilConfig.dryThresholdPercent = 30.0f;
  soilConfig.debug = true;
  reportSetup("Soil", soil.begin(soilConfig));

  LdrConfig ldrConfig;
  ldrConfig.pin = 35;
  ldrConfig.brightnessThreshold = 2000;
  ldrConfig.brighterWhenHigher = true;
  ldrConfig.debug = true;
  reportSetup("LDR", ldr.begin(ldrConfig));

  RfidConfig rfidConfig; // Defaults: SS 5, RST 22, SCK 18, MISO 19, MOSI 23.
  rfidConfig.debug = true;
  reportSetup("RFID", rfid.begin(rfidConfig));

  RelayConfig relayConfig;
  relayConfig.pin = 26;
  relayConfig.activeHigh = false;
  relayConfig.initialOn = false;
  relayConfig.debug = true;
  reportSetup("Relay", relay.begin(relayConfig));

  LcdConfig lcdConfig; // 16-pin parallel wiring, 4-bit mode: RS 25, E 26, D4-D7 27/14/32/33, RW to GND.
  lcdConfig.rsPin = 25;
  lcdConfig.enablePin = 26;
  lcdConfig.d4Pin = 27;
  lcdConfig.d5Pin = 14;
  lcdConfig.d6Pin = 32;
  lcdConfig.d7Pin = 33;
  lcdConfig.debug = true;
  reportSetup("LCD", lcd.begin(lcdConfig));
  if (lcd.read().status == DriverStatus::Ok) {
    lcd.print("IoT drivers");
    lcd.setCursor(0, 1);
    lcd.print("waiting...");
  }
}

void loop() {
  // Poll RFID frequently so brief card presentations are not missed.
  RfidOutput card = rfid.read();
  if (card.status == DriverStatus::Ok && card.cardDetected) {
    Serial.printf("Card scanned: %s\n", card.uidText);
  } else if (card.status == DriverStatus::ReadError) {
    Serial.println("Card read failed");
  }

  // Sample the other sensors every two seconds without blocking RFID polling.
  static unsigned long lastSampleMs = 0;
  if (millis() - lastSampleMs >= 2000UL) {
    lastSampleMs = millis();

    Dht11Output climate = dht.read();
    if (climate.status == DriverStatus::Ok) {
      Serial.printf("Climate: %.1f C, %.1f%% humidity\n",
                    climate.temperatureC, climate.humidityPercent);
    }

    SoilMoistureOutput moisture = soil.read();
    if (moisture.status == DriverStatus::Ok) {
      Serial.printf("Soil: %.1f%% (%s)\n", moisture.moisturePercent,
                    moisture.isDry ? "dry" : "not dry");
    }

    LdrOutput light = ldr.read();
    if (light.status == DriverStatus::Ok) {
      Serial.printf("Light: %s (raw %d)\n", light.isDay ? "day" : "night", light.rawValue);
    }

    RelayOutput relayState = relay.read();
    if (relayState.status == DriverStatus::Ok) {
      Serial.printf("Relay commanded state: %s\n", relayState.isOn ? "on" : "off");
    }
    // Choose your own control logic before using relay.on(), relay.off(), or relay.set(true).

    // Mirror the climate reading on the display's second row; the first
    // line keeps its welcome text.
    if (lcd.read().status == DriverStatus::Ok) {
      lcd.setCursor(0, 1);
      if (climate.status == DriverStatus::Ok) {
        lcd.print(climate.temperatureC, 1);
        lcd.print("C ");
        lcd.print(climate.humidityPercent, 0);
        lcd.print("%      "); // Pad over any longer value printed earlier.
      } else {
        lcd.print("no sensor yet ");
      }
    }
  }
}
