#include "RelayDriver.h" // Wokwi relay module.

RelayDriver relay;
bool relayIsOn = false;

void setup() {
  Serial.begin(115200);

  RelayConfig config;
  config.pin = 26;
  config.activeHigh = false;
  config.initialOn = false;
  config.debug = true;
  DriverStatus status = relay.begin(config);
  Serial.printf("Relay setup: %s\n", driverStatusToString(status));
}

void loop() {
  relayIsOn = !relayIsOn;
  RelayOutput state = relay.set(relayIsOn);
  if (state.status == DriverStatus::Ok) {
    Serial.printf("Relay command: %s\n", state.isOn ? "on" : "off");
  } else {
    Serial.printf("Relay command failed: %s\n", driverStatusToString(state.status));
  }
  delay(2000);
}
