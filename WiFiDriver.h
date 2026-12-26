
#ifndef WIFI_DRIVER_H
#define WIFI_DRIVER_H

#include <Arduino.h>
#include <WiFi.h>

// -------------------- WiFi Configuration --------------------

struct WiFiConfig {
    const char* ssid;
    const char* password;
    unsigned long connectionTimeoutMs;
};

// -------------------- WiFi Driver --------------------

class WiFiDriver {

public:

    // Constructor
    WiFiDriver(const WiFiConfig& config);

    // Connect to WiFi
    bool connectWiFi();

    // Check WiFi connection status
    bool isWiFiConnected() const;

    // Disconnect from WiFi
    void disconnectWiFi();

private:

    WiFiConfig wifiConfig_;

};

#endif
