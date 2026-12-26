// Minimal ThingsBoard MQTT example: WiFi, token authentication, telemetry,
// shared-attribute updates and server-side RPC requests.

#include "WiFiDriver.h"
#include "PlatformDriver.h"
#include "JsonPayload.h"

WiFiDriver wifi;
PlatformDriver platform;

void handleMqttMessage(const char* topic, const byte* payload,
                       unsigned int length) {
  char message[128];
  const unsigned int copied = length < sizeof(message) - 1
                                  ? length
                                  : sizeof(message) - 1;
  memcpy(message, payload, copied);
  message[copied] = '\0';
  Serial.printf("[App] %s -> %s\n", topic, message);

  const unsigned int requestId = PlatformDriver::rpcRequestIdFromTopic(topic);
  if (requestId != 0) {
    JsonPayload response;
    response.addString("result", strcmp(message, "ping") == 0 ? "pong"
                                                              : "unknown");
    platform.sendMqttRpcResponse(requestId, response);
  }
}

void setup() {
  Serial.begin(115200);

  WiFiConfig wifiConfig;
  wifiConfig.ssid = "YOUR_WIFI_SSID";
  wifiConfig.password = "YOUR_WIFI_PASSWORD";
  if (wifi.begin(wifiConfig) != DriverStatus::Ok) return;

  PlatformConfig config;
  config.serverAddress = "thingsboard.cloud";
  config.accessToken = "YOUR_DEVICE_ACCESS_TOKEN";
  config.clientID = "esp32-platform-example";
  config.mqttPort = 1883;
  if (platform.begin(config) != DriverStatus::Ok) return;

  platform.setMqttCallback(handleMqttMessage);
  if (platform.connectMqtt() == DriverStatus::Ok) {
    platform.subscribeMqttAttributes();
    platform.subscribeMqttRpc();
  }
}

void loop() {
  platform.loop();
  if (!platform.isMqttConnected()) {
    if (platform.connectMqtt() == DriverStatus::Ok) {
      // The driver restores remembered topics; these calls are idempotent.
      platform.subscribeMqttAttributes();
      platform.subscribeMqttRpc();
    }
    return;
  }

  static unsigned long lastTelemetryMs = 0;
  if (millis() - lastTelemetryMs < 10000UL) return;
  lastTelemetryMs = millis();

  JsonPayload telemetry;
  telemetry.add("uptimeMs", static_cast<unsigned long>(millis()));
  telemetry.addBoolean("online", true);
  platform.sendMqttTelemetry(telemetry);
}
