#pragma once

#include "DriverCommon.h"
#include "JsonPayload.h"
#include <WiFiClient.h>
#include <PubSubClient.h>

// ThingsBoard MQTT settings. The access token is the MQTT username and the
// MQTT password is always null.
struct PlatformConfig {
  const char* serverAddress = "";
  const char* accessToken = "";
  const char* clientID = "";
  int mqttPort = 1883;
  unsigned int keepAliveSeconds = 30;
  bool debug = false;
};

using MqttMessageCallback =
    void (*)(const char* topic, const byte* payload, unsigned int length);

class PlatformDriver {
 public:
  PlatformDriver() = default;
  PlatformDriver(const PlatformDriver&) = delete;
  PlatformDriver& operator=(const PlatformDriver&) = delete;

  DriverStatus begin(const PlatformConfig& config);

  DriverStatus connectMqtt();
  bool isMqttConnected();
  void disconnectMqtt();

  DriverStatus sendMqttTelemetry(const String& jsonPayload);
  DriverStatus sendMqttTelemetry(const JsonPayload& payload);
  DriverStatus sendMqttAttributes(const String& jsonPayload);
  DriverStatus sendMqttAttributes(const JsonPayload& payload);
  DriverStatus publishMqtt(const char* topic, const String& payload);
  DriverStatus publishMqtt(const char* topic, const JsonPayload& payload);

  // Accepted subscriptions are restored after each MQTT connection.
  DriverStatus subscribeMqtt(const char* topic);
  DriverStatus unsubscribeMqtt(const char* topic);
  void setMqttCallback(MqttMessageCallback callback);
  DriverStatus subscribeMqttAttributes();
  DriverStatus subscribeMqttRpc();
  DriverStatus sendMqttRpcResponse(unsigned int requestId,
                                   const String& jsonPayload);
  DriverStatus sendMqttRpcResponse(unsigned int requestId,
                                   const JsonPayload& payload);
  static unsigned int rpcRequestIdFromTopic(const char* topic);

  // Pump incoming MQTT messages in the sketch's loop().
  void loop();

 private:
  static const uint8_t kMaxSubscriptions = 8;

  PlatformConfig config_;
  bool initialized_ = false;
  WiFiClient plainClient_;
  PubSubClient mqttClient_;
  MqttMessageCallback callback_ = nullptr;
  String subscriptions_[kMaxSubscriptions];

  bool hasSubscription_(const char* topic) const;
  bool storeSubscription_(const char* topic);
  bool removeSubscription_(const char* topic);
  bool restoreSubscriptions_();
  void handleMessage_(char* topic, byte* payload, unsigned int length);
};
