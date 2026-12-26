// End-to-end platform example: join WiFi, publish telemetry over MQTT
// (plain HTTP as an alternative), and listen on subscribed channels:
// shared attribute updates, server-side RPC requests, and any custom
// topic this device cares about.
//
// Copy WiFiDriver.h/.cpp, PlatformDriver.h/.cpp and DriverCommon.h into
// this sketch folder, then open PlatformUsage.ino.

#include "WiFiDriver.h"
#include "PlatformDriver.h"

WiFiDriver wifi;
PlatformDriver platform;

// Any extra topic the sketch wants to listen on; the driver restores
// subscriptions automatically after every reconnect.
const char* CUSTOM_CHANNEL = "home/room/light";

// Called for every message that arrives on a subscribed topic.
void handleMqttMessage(const char* topic, const byte* payload,
                       unsigned int length) {
  // PubSubClient does not terminate the payload, so copy it first.
  char message[128];
  const unsigned int copied =
      length < sizeof(message) - 1 ? length : sizeof(message) - 1;
  memcpy(message, payload, copied);
  message[copied] = '\0';
  Serial.printf("[App] %s -> %s\n", topic, message);

  // Server-side RPC requests arrive on "v1/devices/me/rpc/request/<id>".
  // Answer each one on the matching response topic.
  const unsigned int requestId = PlatformDriver::rpcRequestIdFromTopic(topic);
  if (requestId != 0) {
    if (strcmp(message, "ping") == 0) {
      platform.sendMqttRpcResponse(requestId, "{\"result\":\"pong\"}");
    } else {
      platform.sendMqttRpcResponse(requestId,
                                   "{\"error\":\"unknown method\"}");
    }
    return;
  }

  // Shared attribute updates arrive on "v1/devices/me/attributes";
  // custom channels such as CUSTOM_CHANNEL land here too.
  if (strcmp(topic, CUSTOM_CHANNEL) == 0) {
    if (strcmp(message, "on") == 0 || strcmp(message, "off") == 0) {
      Serial.printf("[App] Light command: %s\n", message);
      // Drive a RelayDriver here, for example.
    }
  }
}

void setup() {
  Serial.begin(115200);

  WiFiConfig wifiConfig;
  wifiConfig.ssid = "YOUR_WIFI_SSID";
  wifiConfig.password = "YOUR_WIFI_PASSWORD";
  wifiConfig.connectionTimeoutMs = 20000;
  wifiConfig.debug = true;
  const DriverStatus wifiStatus = wifi.begin(wifiConfig);
  Serial.printf("WiFi: %s\n", driverStatusToString(wifiStatus));
  if (wifiStatus != DriverStatus::Ok) {
    return; // Without a network the platform cannot run.
  }

  // For production TLS: set useTls = true, port = 8883, and put the
  // server's root CA PEM string in rootCACertificate.
  MQTTConfig mqttConfig;
  mqttConfig.brokerAddress = "broker.example.com";
  mqttConfig.port = 1883;
  mqttConfig.deviceToken = "YOUR_DEVICE_TOKEN";
  mqttConfig.clientID = ""; // Empty: falls back to the device token.
  mqttConfig.keepAliveSeconds = 60;
  mqttConfig.rootCACertificate = nullptr;
  mqttConfig.useTls = false; // Plain TCP, e.g. a local broker.
  mqttConfig.debug = true;

  // HTTP telemetry is optional; an empty serverAddress disables it and
  // the sketch uses MQTT only.
  HTTPConfig httpConfig;
  httpConfig.serverAddress = "";
  httpConfig.port = 443;
  httpConfig.deviceToken = "YOUR_DEVICE_TOKEN";
  httpConfig.rootCACertificate = nullptr;
  httpConfig.timeoutMs = 10000;
  httpConfig.useTls = true;
  httpConfig.debug = true;

  const DriverStatus platformStatus = platform.begin(httpConfig, mqttConfig);
  Serial.printf("Platform: %s\n", driverStatusToString(platformStatus));
  if (platformStatus != DriverStatus::Ok) {
    return;
  }

  platform.setMqttCallback(handleMqttMessage);
  platform.connectMqtt();

  // Subscribe once in setup(); the driver restores these after every
  // reconnect, so no sketch-side bookkeeping is needed.
  platform.subscribeMqttAttributes(); // Shared attribute updates.
  platform.subscribeMqttRpc();        // Server-side RPC requests.
  platform.subscribeMqtt(CUSTOM_CHANNEL);
}

void loop() {
  // Pumps the MQTT client so subscribed messages reach the callback.
  platform.loop();

  static unsigned long lastTelemetryMs = 0;
  if (millis() - lastTelemetryMs >= 10000UL) {
    lastTelemetryMs = millis();

    // connectMqtt() is cheap while connected and restores subscriptions
    // whenever it has to reconnect.
    if (!platform.isMqttConnected()) {
      platform.connectMqtt();
      return;
    }

    char json[96];
    snprintf(json, sizeof(json), "{\"uptimeMs\":%lu}",
             static_cast<unsigned long>(millis()));
    platform.sendMqttTelemetry(json);

    // If HTTP telemetry is configured, mirror the payload there:
    // platform.sendHttpTelemetry(json);
  }
}
