#include "WiFiDriver.h"

DriverStatus WiFiDriver::begin(const WiFiConfig& config) {
  initialized_ = false;
  config_ = config;

  if (config_.ssid == nullptr || config_.ssid[0] == '\0' ||
      config_.connectionTimeoutMs == 0) {
    if (config_.debug) Serial.println("[WiFi] Invalid configuration");
    return DriverStatus::InvalidConfig;
  }

  // Station mode and auto-reconnect let the core recover after a router
  // drops us, without the sketch having to poll for it.
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(config_.ssid, config_.password ? config_.password : "");

  if (config_.debug) Serial.printf("[WiFi] Connecting to \"%s\"", config_.ssid);

  const unsigned long startMs = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - startMs >= config_.connectionTimeoutMs) {
      // Stop the attempt so the sketch gets a clean failure instead of a
      // connection that might complete later. begin() can be called again.
      WiFi.disconnect(false, false);
      if (config_.debug) Serial.println("\n[WiFi] Connection timed out");
      return DriverStatus::ReadError;
    }
    delay(250);
    if (config_.debug) Serial.print('.');
  }

  initialized_ = true;
  if (config_.debug) {
    Serial.printf("\n[WiFi] Connected, IP: %s, RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(),
                  static_cast<int>(WiFi.RSSI()));
  }
  return DriverStatus::Ok;
}

WiFiOutput WiFiDriver::read() {
  WiFiOutput output;
  if (!initialized_) return output;

  output.status = DriverStatus::Ok;
  output.isConnected = WiFi.status() == WL_CONNECTED;
  if (output.isConnected) {
    output.rssiDbm = WiFi.RSSI();
    snprintf(output.localIp, sizeof(output.localIp), "%s",
             WiFi.localIP().toString().c_str());
  }
  if (config_.debug) {
    Serial.printf("[WiFi] Connected: %s", output.isConnected ? "yes" : "no");
    if (output.isConnected) {
      Serial.printf(", IP: %s, RSSI: %d dBm", output.localIp,
                    static_cast<int>(output.rssiDbm));
    }
    Serial.println();
  }
  return output;
}

void WiFiDriver::disconnect() {
  if (!initialized_) return;
  WiFi.disconnect(false, false);
  if (config_.debug) Serial.println("[WiFi] Disconnected");
}
