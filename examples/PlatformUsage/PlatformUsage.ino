// End-to-end ThingsBoard example: join WiFi, connect to the ThingsBoard
// MQTT endpoint, publish generated JSON telemetry, and receive attribute
// updates and server-side RPC requests. Set USE_MQTT to false to use the
// ThingsBoard HTTP device API instead.
//
// Copy WiFiDriver.h/.cpp, PlatformDriver.h/.cpp, JsonPayload.h/.cpp and
// DriverCommon.h into this sketch folder, then open PlatformUsage.ino.

#include "WiFiDriver.h"
#include "PlatformDriver.h"
#include "JsonPayload.h"

WiFiDriver wifi;
PlatformDriver platform;

const bool USE_MQTT = true;  // Set false to send telemetry over HTTP.

// Called for every message that arrives on a subscribed ThingsBoard topic.
void handleMqttMessage(const char* topic, const byte* payload,
                       unsigned int length) {
  // PubSubClient does not terminate the payload, so copy it first.
  char message[128];
  const unsigned int copied =
      length < sizeof(message) - 1 ? length : sizeof(message) - 1;
  memcpy(message, payload, copied);
  message[copied] = '\0';
  Serial.printf("[App] %s -> %s\n", topic, message);

  // Server-side RPC requests arrive on v1/devices/me/rpc/request/<id>.
  // Build the response with JsonPayload instead of writing JSON by hand.
  const unsigned int requestId = PlatformDriver::rpcRequestIdFromTopic(topic);
  if (requestId != 0) {
    JsonPayload response;
    if (strcmp(message, "ping") == 0) {
      response.addString("result", "pong");
    } else {
      response.addString("error", "unknown method");
    }
    platform.sendMqttRpcResponse(requestId, response);
    return;
  }

  // Shared attribute updates arrive on v1/devices/me/attributes. The
  // payload is JSON; parse it here if the sketch needs individual fields.
  if (strcmp(topic, "v1/devices/me/attributes") == 0) {
    Serial.printf("[App] Shared attributes: %s\n", message);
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
  if (wifiStatus != DriverStatus::Ok) return;

  PlatformConfig platformConfig;
  platformConfig.serverAddress = "thingsboard.cloud";  // Or your own TB host.
  platformConfig.username = "YOUR_MQTT_USERNAME";
  platformConfig.password = "YOUR_MQTT_PASSWORD";
  // ThingsBoard's HTTP device API requires the device access token in the
  // URL. It does not authenticate with MQTT Basic username/password.
  platformConfig.accessToken = "YOUR_DEVICE_ACCESS_TOKEN";
  platformConfig.clientID = "esp32-platform-example";
  platformConfig.useTls = false;  // Development; use TLS and a CA in production.
  platformConfig.httpPort = 80;
  platformConfig.mqttPort = 1883;
  platformConfig.debug = true;

  const DriverStatus platformStatus = platform.begin(platformConfig);
  Serial.printf("Platform: %s\n", driverStatusToString(platformStatus));
  if (platformStatus != DriverStatus::Ok) return;

  if (USE_MQTT) {
    platform.setMqttCallback(handleMqttMessage);
    if (platform.connectMqtt() == DriverStatus::Ok) {
      // These subscriptions are restored automatically after reconnects.
      platform.subscribeMqttAttributes();
      platform.subscribeMqttRpc();
    }
  }
}

void loop() {
  platform.loop();  // Delivers MQTT messages when MQTT is enabled.

  static unsigned long lastTelemetryMs = 0;
  if (millis() - lastTelemetryMs < 10000UL) return;
  lastTelemetryMs = millis();

  // The builder creates {"uptimeMs":...,"online":true}; the same object
  // can be sent through either transport without writing JSON manually.
  JsonPayload telemetry;
  telemetry.add("uptimeMs", static_cast<unsigned long>(millis()));
  telemetry.addBoolean("online", true);

  if (USE_MQTT) {
    if (!platform.isMqttConnected()) {
      platform.connectMqtt();
      return;
    }
    platform.sendMqttTelemetry(telemetry);
  } else {
    platform.sendHttpTelemetry(telemetry);

    // HTTP receive example (call periodically, not on every loop):
    // HttpOutput updates = platform.receiveHttpAttributeUpdates(20000);
    // if (updates.status == DriverStatus::Ok) {
    //   Serial.println(updates.body.c_str());
    // }
  }
}
