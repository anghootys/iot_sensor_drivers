#ifndef PLATFORM_DRIVER_H
#define PLATFORM_DRIVER_H

#include "DriverCommon.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>

// -------------------- HTTP configuration --------------------

// Settings for the HTTPS telemetry endpoint (ThingsBoard-style
// /api/v1/<device token>/telemetry). A transport whose address is empty
// counts as disabled: its methods then report NotInitialized instead of
// trying to connect.
struct HTTPConfig {
  const char* serverAddress = "";           // Host, e.g. "thingsboard.example.com".
  int port = 443;                           // 443 with TLS, 80 without.
  const char* deviceToken = "";             // Device access token, used in the URL.
  const char* rootCACertificate = nullptr;  // PEM string; required when useTls is true.
  unsigned long timeoutMs = 10000;          // Request timeout in milliseconds.
  bool useTls = true;                       // Set false for plain HTTP on trusted networks.
  bool debug = false;                       // Print labeled diagnostics.
};

// -------------------- MQTT configuration --------------------

// Settings for the MQTT connection, where the device access token is sent
// as the MQTT username. An empty brokerAddress disables the transport.
struct MQTTConfig {
  const char* brokerAddress = "";           // Broker host.
  int port = 8883;                          // 8883 with TLS, 1883 without.
  const char* deviceToken = "";             // Sent as the MQTT username.
  const char* clientID = "";                // Falls back to the device token when empty.
  int keepAliveSeconds = 60;                // MQTT keep-alive interval in seconds.
  const char* rootCACertificate = nullptr;  // PEM string; required when useTls is true.
  bool useTls = true;                       // Set false for a plain local broker.
  bool debug = false;                       // Print labeled diagnostics.
};

// -------------------- MQTT callback --------------------

// Receives every message that arrives on a subscribed topic, so the sketch
// can react to server-sent commands and attribute updates.
using MqttMessageCallback =
    void (*)(const char* topic,
             const byte* payload,
             unsigned int length);

// -------------------- Platform driver --------------------

// Sends telemetry over HTTP or MQTT and receives server-sent messages.
//
// Follows the shared driver pattern: call begin() once with both
// configurations, then drive the driver from the sketch's loop() with
// connectMqtt() (safe to call repeatedly) and loop().
//
// Subscriptions survive reconnects: every topic accepted by
// subscribeMqtt() is remembered and restored automatically the next time
// connectMqtt() succeeds, so a sketch can subscribe once in setup().
//
// Status mapping for the MQTT methods: connect/WiFi failures report
// ReadError, while a publish or subscribe that the broker rejects reports
// WriteError.
class PlatformDriver {
 public:
  PlatformDriver() = default;
  PlatformDriver(const PlatformDriver&) = delete;
  PlatformDriver& operator=(const PlatformDriver&) = delete;

  // Validates both configurations and prepares the clients. A transport
  // with an empty address is left disabled; an inconsistent configuration
  // (e.g. TLS without a CA certificate) returns InvalidConfig. Network
  // work happens later in connectMqtt() and sendHttpTelemetry().
  DriverStatus begin(const HTTPConfig& httpConfig, const MQTTConfig& mqttConfig);

  // -------------------- HTTP --------------------

  // POSTs a JSON payload to the configured telemetry endpoint. Reports
  // ReadError when the request could not be completed or the server did
  // not answer with 2xx.
  DriverStatus sendHttpTelemetry(const String& jsonPayload);

  // -------------------- MQTT connection --------------------

  // Connects to the broker and returns Ok when connected. Safe to call
  // repeatedly: it returns Ok immediately if the connection is already up.
  DriverStatus connectMqtt();
  bool isMqttConnected() const;
  // Closes the MQTT connection.
  void disconnectMqtt();

  // -------------------- MQTT publishing --------------------

  // Publishes telemetry JSON to the standard ThingsBoard telemetry topic.
  DriverStatus sendMqttTelemetry(const String& jsonPayload);
  // Publishes an arbitrary payload to an arbitrary topic.
  DriverStatus publishMqtt(const char* topic, const String& payload);

  // -------------------- MQTT subscriptions --------------------

  // Receives messages published to a topic through the callback set with
  // setMqttCallback(). The topic is remembered and restored automatically
  // after a reconnect; the driver tracks up to kMaxSubscriptions topics.
  // Call after connectMqtt() has succeeded.
  DriverStatus subscribeMqtt(const char* topic);
  // Stops receiving messages on a topic and forgets it, so it is not
  // restored after a reconnect.
  DriverStatus unsubscribeMqtt(const char* topic);
  // Registers the function that receives incoming MQTT messages.
  void setMqttCallback(MqttMessageCallback callback);

  // -------------------- ThingsBoard helpers --------------------

  // Subscribes to shared attribute updates (v1/devices/me/attributes).
  DriverStatus subscribeMqttAttributes();
  // Subscribes to server-side RPC requests (v1/devices/me/rpc/request/+).
  // Each incoming request is answered with sendMqttRpcResponse(), using
  // the id returned by rpcRequestIdFromTopic() for its topic.
  DriverStatus subscribeMqttRpc();
  // Replies to an RPC request on the matching response topic.
  DriverStatus sendMqttRpcResponse(unsigned int requestId,
                                   const String& jsonPayload);
  // Extracts the request id from a "v1/devices/me/rpc/request/<id>" topic
  // as delivered to the callback, so the sketch can answer with
  // sendMqttRpcResponse(). Returns 0 when the topic does not match or
  // carries no numeric id.
  static unsigned int rpcRequestIdFromTopic(const char* topic);

  // -------------------- Main loop --------------------

  // Pumps the MQTT client so incoming messages are delivered to the
  // callback. Call it from the sketch's loop().
  void loop();

 private:
  // -------------------- Configuration --------------------

  HTTPConfig httpConfig_;
  MQTTConfig mqttConfig_;
  bool httpEnabled_ = false;  // True when begin() accepted the HTTP config.
  bool mqttEnabled_ = false;  // True when begin() accepted the MQTT config.

  // -------------------- Network clients --------------------

  // Plain clients for non-TLS connections; secure clients are used when
  // the matching config sets useTls.
  WiFiClient httpPlainClient_;
  WiFiClientSecure httpSecureClient_;
  WiFiClient mqttPlainClient_;
  WiFiClientSecure mqttSecureClient_;

  HTTPClient httpClient_;
  PubSubClient mqttClient_;
  MqttMessageCallback mqttCallback_ = nullptr;

  // -------------------- MQTT subscriptions --------------------

  // Subscribed topics are kept here so a reconnect can restore them.
  // Strings are used because the sketch may pass a temporary buffer.
  static constexpr uint8_t kMaxSubscriptions = 8;
  String subscriptions_[kMaxSubscriptions];

  bool storeSubscription_(const char* topic);
  bool removeSubscription_(const char* topic);
  bool restoreSubscriptions_();

  // Forwards an incoming MQTT message to the sketch's callback.
  void handleMqttMessage_(char* topic, byte* payload, unsigned int length);
};

#endif
