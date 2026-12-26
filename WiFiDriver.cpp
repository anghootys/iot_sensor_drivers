
#include "WiFiDriver.h"

// -------------------- Constructor --------------------

WiFiDriver::WiFiDriver(const WiFiConfig& config)
    : wifiConfig_(config) {
}


// -------------------- WiFi Connection --------------------

bool WiFiDriver::connectWiFi() {

    // Check whether WiFi is already connected
    if (WiFi.status() == WL_CONNECTED) {
        return true;
    }

    // Check if the SSID is valid
    if (wifiConfig_.ssid == nullptr || wifiConfig_.ssid[0] == '\0') {
        return false;
    }

    // Set ESP32 to Station mode
    WiFi.mode(WIFI_STA);

    // Enable automatic reconnection
    WiFi.setAutoReconnect(true);

    // Start connecting to the WiFi network
    WiFi.begin(
        wifiConfig_.ssid,
        wifiConfig_.password ? wifiConfig_.password : ""
    );

    // Store the connection start time
    unsigned long startTime = millis();

    // Wait until connected or timeout
    while (WiFi.status() != WL_CONNECTED) {

        // Check whether the connection timeout has expired
        if (millis() - startTime >= wifiConfig_.connectionTimeoutMs) {
            return false;
        }

        delay(250);
    }

    // Connection successful
    return true;
}


// -------------------- WiFi Connection Status --------------------

bool WiFiDriver::isWiFiConnected() const {

    return WiFi.status() == WL_CONNECTED;

}


// -------------------- WiFi Disconnection --------------------

void WiFiDriver::disconnectWiFi() {

    // Disconnect from the current WiFi network
    WiFi.disconnect(false, false);

}
