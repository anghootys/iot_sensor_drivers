#ifndef WIFI_DRIVER_H
#define WIFI_DRIVER_H

#include "DriverCommon.h"
#include <WiFi.h>

// Network configuration. Every field has a default so a sketch only needs
// to override what it cares about.
struct WiFiConfig {
  const char* ssid = "";                      // Network name to join.
  const char* password = "";                  // Leave empty for open networks.
  unsigned long connectionTimeoutMs = 20000;  // Give up connecting after this.
  bool debug = false;                         // Print labeled diagnostics.
};

// Snapshot of the radio's current state, returned by read().
struct WiFiOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  bool isConnected = false;
  int32_t rssiDbm = 0;    // Signal strength; meaningful while connected only.
  char localIp[16] = "";  // Dotted quad such as "192.168.1.42"; empty offline.
};

// Drives the ESP32 station-mode WiFi connection with the same
// begin()/read() pattern as the sensor drivers.
//
// begin() blocks until the network is joined or the timeout expires.
// Afterwards read() gives a non-blocking snapshot of the connection;
// call it whenever the sketch needs to know whether the network is up.
class WiFiDriver {
 public:
  WiFiDriver() = default;
  WiFiDriver(const WiFiDriver&) = delete;
  WiFiDriver& operator=(const WiFiDriver&) = delete;

  // Joins the network, waiting up to connectionTimeoutMs. Returns
  // InvalidConfig for a missing SSID or zero timeout, ReadError when the
  // network did not come up in time, and Ok once connected. Call begin()
  // again to retry after a failed attempt.
  DriverStatus begin(const WiFiConfig& config);

  // Returns the current connection state without blocking.
  WiFiOutput read();

  // Non-blocking connection maintenance. Call this from loop() after begin().
  // A disconnected station is retried every 10 seconds until it connects.
  void maintain();

  // Leaves the network. The driver stays initialized; reconnect by
  // calling begin() again. Automatic maintenance is stopped until begin()
  // is called again.
  void disconnect();

 private:
  WiFiConfig config_;
  bool initialized_ = false;
  bool retryEnabled_ = false;
  unsigned long lastAttemptMs_ = 0;
};

#endif
