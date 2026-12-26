// ThingsBoard HTTP and MQTT transport driver.
// Configure once with PlatformConfig, then use the same JsonPayload for
// telemetry, attributes and RPC responses over either protocol.
#ifndef PLATFORM_DRIVER_H
#define PLATFORM_DRIVER_H

#include "DriverCommon.h"
#include "JsonPayload.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>

// -------------------- HTTP configuration --------------------

// Settings for the ThingsBoard HTTP device API. serverAddress is the
// ThingsBoard host, not a third-party HTTP gateway. deviceToken is the
// device access token placed in /api/v1/<token>/... URLs.
struct HTTPConfig {
  const char* serverAddress = "";
  int port = 443;
  const char* deviceToken = "";
  const char* rootCACertificate = nullptr;
  unsigned long timeoutMs = 10000;
  bool useTls = true;
  bool debug = false;
};

// -------------------- MQTT configuration --------------------

// Settings for the ThingsBoard MQTT endpoint. username/password select
// MQTT Basic authentication. For access-token credentials, leave username
// empty and set deviceToken; the token is then sent as the MQTT username.
struct MQTTConfig {
  const char* brokerAddress = "";
  int port = 8883;
  const char* deviceToken = "";
  const char* clientID = "";
  int keepAliveSeconds = 60;
  const char* rootCACertificate = nullptr;
  bool useTls = true;
  bool debug = false;
  const char* username = "";  // MQTT Basic username; overrides deviceToken.
  const char* password = "";  // MQTT Basic password; empty for token auth.
};

// -------------------- One-platform configuration --------------------

// Recommended configuration for a ThingsBoard device. Both transports use
// the same ThingsBoard host. enableHttp/enableMqtt let a sketch use just
// one protocol without supplying credentials for the other one.
struct PlatformConfig {
  const char* serverAddress = "";  // ThingsBoard host, e.g. thingsboard.cloud.
  const char* username = "";       // MQTT Basic username (optional clientID too).
  const char* password = "";       // MQTT Basic password.
  const char* accessToken = "";    // HTTP device access token.
  const char* clientID = "";       // Optional ThingsBoard MQTT client id.
  int httpPort = 443;
  int mqttPort = 8883;
  unsigned long httpTimeoutMs = 10000;
  int keepAliveSeconds = 60;
  const char* rootCACertificate = nullptr;
  bool useTls = true;
  bool enableHttp = true;
  bool enableMqtt = true;
  bool debug = false;
};

// -------------------- HTTP response --------------------

// Returned by HTTP receive operations. body contains the JSON response;
// check status before using it. responseCode is the HTTP status code, or
// a negative transport error code.
struct HttpOutput {
  DriverStatus status = DriverStatus::NotInitialized;
  int responseCode = -1;
  String body;
};

// -------------------- MQTT callback --------------------

// Receives every message that arrives on a subscribed topic, so the sketch
// can react to server-sent commands and attribute updates.
using MqttMessageCallback =
    void (*)(const char* topic,
             const byte* payload,
             unsigned int length);

// -------------------- Platform driver --------------------

// Sends and receives ThingsBoard data over HTTP or MQTT. begin(PlatformConfig)
// is the short form; begin(HTTPConfig, MQTTConfig) remains available for
// sketches that need independent transport settings.
//
// Subscriptions survive reconnects: every topic accepted by subscribeMqtt()
// is remembered and restored automatically the next time connectMqtt()
// succeeds. Call loop() from the sketch's loop() to deliver messages.
class PlatformDriver {
 public:
  PlatformDriver() = default;
  PlatformDriver(const PlatformDriver&) = delete;
  PlatformDriver& operator=(const PlatformDriver&) = delete;

  // Configures one ThingsBoard host and the requested transports. HTTP
  // requires an access token; MQTT can use username/password or an access
  // token. Network work happens in connectMqtt() and the HTTP methods.
  DriverStatus begin(const PlatformConfig& config);

  // Validates both configurations and prepares the clients. A transport
  // with an empty address is left disabled; an inconsistent configuration
  // returns InvalidConfig.
  DriverStatus begin(const HTTPConfig& httpConfig, const MQTTConfig& mqttConfig);

  // -------------------- HTTP sending --------------------

  // POSTs JSON to the ThingsBoard telemetry or client-attribute endpoint.
  // The JsonPayload overloads generate the JSON for the sketch.
  DriverStatus sendHttpTelemetry(const String& jsonPayload);
  DriverStatus sendHttpTelemetry(const JsonPayload& payload);
  DriverStatus sendHttpAttributes(const String& jsonPayload);
  DriverStatus sendHttpAttributes(const JsonPayload& payload);

  // -------------------- HTTP receiving --------------------

  // Gets client/shared attribute values. Either key list may be null or
  // empty; keys are URL-encoded by the driver.
  HttpOutput receiveHttpAttributes(const char* clientKeys = nullptr,
                                   const char* sharedKeys = nullptr);
  // Long-polls shared attribute updates. timeoutMs is sent to ThingsBoard;
  // the HTTP socket timeout allows a little extra time for the response.
  HttpOutput receiveHttpAttributeUpdates(unsigned long timeoutMs = 20000);
  // Long-polls a server-side RPC request and returns its JSON body.
  HttpOutput receiveHttpRpc(unsigned long timeoutMs = 20000);
  // Replies to an HTTP server-side RPC request.
  DriverStatus sendHttpRpcResponse(unsigned int requestId,
                                   const String& jsonPayload);
  DriverStatus sendHttpRpcResponse(unsigned int requestId,
                                   const JsonPayload& payload);

  // -------------------- MQTT connection --------------------

  // Connects to ThingsBoard MQTT and returns Ok when connected. Safe to
  // call repeatedly: it returns Ok immediately if already connected.
  DriverStatus connectMqtt();
  bool isMqttConnected();
  void disconnectMqtt();

  // -------------------- MQTT publishing --------------------

  DriverStatus sendMqttTelemetry(const String& jsonPayload);
  DriverStatus sendMqttTelemetry(const JsonPayload& payload);
  DriverStatus sendMqttAttributes(const String& jsonPayload);
  DriverStatus sendMqttAttributes(const JsonPayload& payload);
  DriverStatus publishMqtt(const char* topic, const String& payload);
  DriverStatus publishMqtt(const char* topic, const JsonPayload& payload);

  // -------------------- MQTT subscriptions --------------------

  // The topic is remembered and restored automatically after reconnect.
  DriverStatus subscribeMqtt(const char* topic);
  DriverStatus unsubscribeMqtt(const char* topic);
  void setMqttCallback(MqttMessageCallback callback);

  // -------------------- ThingsBoard helpers --------------------

  DriverStatus subscribeMqttAttributes();
  DriverStatus subscribeMqttRpc();
  DriverStatus sendMqttRpcResponse(unsigned int requestId,
                                   const String& jsonPayload);
  DriverStatus sendMqttRpcResponse(unsigned int requestId,
                                   const JsonPayload& payload);
  // Extracts the request id from v1/devices/me/rpc/request/<id>.
  static unsigned int rpcRequestIdFromTopic(const char* topic);

  // -------------------- Main loop --------------------

  // Pumps the MQTT client so incoming messages reach the callback.
  void loop();

 private:
  HTTPConfig httpConfig_;
  MQTTConfig mqttConfig_;
  bool httpEnabled_ = false;
  bool mqttEnabled_ = false;

  WiFiClient httpPlainClient_;
  WiFiClientSecure httpSecureClient_;
  WiFiClient mqttPlainClient_;
  WiFiClientSecure mqttSecureClient_;

  HTTPClient httpClient_;
  PubSubClient mqttClient_;
  MqttMessageCallback mqttCallback_ = nullptr;

  static constexpr uint8_t kMaxSubscriptions = 8;
  String subscriptions_[kMaxSubscriptions];

  bool storeSubscription_(const char* topic);
  bool removeSubscription_(const char* topic);
  bool restoreSubscriptions_();
  void handleMqttMessage_(char* topic, byte* payload, unsigned int length);

  String httpUrl_(const String& resource) const;
  HttpOutput performHttpRequest_(const char* method, const String& resource,
                                 const String& payload,
                                 unsigned long timeoutMs,
                                 bool writeOperation);
};

#endif
