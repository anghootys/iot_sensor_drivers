#include "PlatformDriver.h"
#include <WiFi.h>
#include <string.h>

namespace {

const char* TELEMETRY_TOPIC = "v1/devices/me/telemetry";
const char* ATTRIBUTES_TOPIC = "v1/devices/me/attributes";
const char* RPC_REQUEST_TOPIC = "v1/devices/me/rpc/request/+";
const uint16_t MQTT_BUFFER_SIZE = 1024;

bool hasText(const char* value) {
  return value != nullptr && value[0] != '\0';
}

bool jsonReady(const JsonPayload& payload) {
  return payload.isValid() && !payload.isEmpty();
}

}  // namespace

DriverStatus PlatformDriver::begin(const PlatformConfig& config) {
  if (initialized_) mqttClient_.disconnect();
  initialized_ = false;
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) subscriptions_[i] = "";

  if (!hasText(config.serverAddress) || !hasText(config.accessToken) ||
      config.mqttPort <= 0 || config.mqttPort > 65535 ||
      config.keepAliveSeconds == 0 || config.keepAliveSeconds > 65535) {
    return DriverStatus::InvalidConfig;
  }

  config_ = config;
  mqttClient_.setClient(plainClient_);
  mqttClient_.setCallback(
      [this](char* topic, byte* payload, unsigned int length) {
        handleMessage_(topic, payload, length);
      });
  mqttClient_.setBufferSize(MQTT_BUFFER_SIZE);
  initialized_ = true;
  return DriverStatus::Ok;
}

DriverStatus PlatformDriver::connectMqtt() {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (mqttClient_.connected()) return DriverStatus::Ok;
  if (WiFi.status() != WL_CONNECTED) return DriverStatus::ReadError;

  mqttClient_.setServer(config_.serverAddress, config_.mqttPort);
  mqttClient_.setKeepAlive(static_cast<uint16_t>(config_.keepAliveSeconds));
  const char* clientId = hasText(config_.clientID) ? config_.clientID
                                                   : config_.accessToken;
  if (config_.debug) {
    Serial.printf("[MQTT] Connecting to %s:%d\n", config_.serverAddress,
                  config_.mqttPort);
  }

  // ThingsBoard access-token authentication: token as username, no password.
  if (!mqttClient_.connect(clientId, config_.accessToken, nullptr)) {
    if (config_.debug) {
      Serial.printf("[MQTT] Connect failed, state: %d\n", mqttClient_.state());
    }
    return DriverStatus::ReadError;
  }

  // A broker session does not retain subscriptions after a disconnect.
  if (!restoreSubscriptions_()) {
    mqttClient_.disconnect();
    return DriverStatus::WriteError;
  }
  return DriverStatus::Ok;
}

bool PlatformDriver::isMqttConnected() {
  return initialized_ && mqttClient_.connected();
}

void PlatformDriver::disconnectMqtt() {
  if (initialized_) mqttClient_.disconnect();
}

DriverStatus PlatformDriver::sendMqttTelemetry(const String& jsonPayload) {
  return publishMqtt(TELEMETRY_TOPIC, jsonPayload);
}

DriverStatus PlatformDriver::sendMqttTelemetry(const JsonPayload& payload) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendMqttTelemetry(payload.toString());
}

DriverStatus PlatformDriver::sendMqttAttributes(const String& jsonPayload) {
  return publishMqtt(ATTRIBUTES_TOPIC, jsonPayload);
}

DriverStatus PlatformDriver::sendMqttAttributes(const JsonPayload& payload) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendMqttAttributes(payload.toString());
}

DriverStatus PlatformDriver::publishMqtt(const char* topic,
                                         const String& payload) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (!hasText(topic) || payload.isEmpty()) return DriverStatus::InvalidConfig;
  if (!mqttClient_.connected()) return DriverStatus::ReadError;
  return mqttClient_.publish(topic, payload.c_str()) ? DriverStatus::Ok
                                                     : DriverStatus::WriteError;
}

DriverStatus PlatformDriver::publishMqtt(const char* topic,
                                         const JsonPayload& payload) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return publishMqtt(topic, payload.toString());
}

DriverStatus PlatformDriver::subscribeMqtt(const char* topic) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (!hasText(topic)) return DriverStatus::InvalidConfig;
  if (!mqttClient_.connected()) return DriverStatus::ReadError;

  // Avoid a duplicate SUBSCRIBE when a sketch repeats its setup after a
  // reconnect; connectMqtt() has already restored remembered topics.
  if (hasSubscription_(topic)) return DriverStatus::Ok;
  if (!mqttClient_.subscribe(topic)) return DriverStatus::WriteError;
  if (!storeSubscription_(topic) && config_.debug) {
    Serial.printf("[MQTT] Subscription list full; %s will not be restored\n",
                  topic);
  }
  return DriverStatus::Ok;
}

DriverStatus PlatformDriver::unsubscribeMqtt(const char* topic) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (!hasText(topic)) return DriverStatus::InvalidConfig;
  // Forget the topic first so a reconnect does not restore it.
  removeSubscription_(topic);
  if (!mqttClient_.connected()) return DriverStatus::ReadError;
  return mqttClient_.unsubscribe(topic) ? DriverStatus::Ok
                                        : DriverStatus::WriteError;
}

bool PlatformDriver::hasSubscription_(const char* topic) const {
  if (topic == nullptr) return false;
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) {
    if (subscriptions_[i] == topic) return true;
  }
  return false;
}

bool PlatformDriver::storeSubscription_(const char* topic) {
  if (topic == nullptr) return false;
  if (hasSubscription_(topic)) return true;
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) {
    if (subscriptions_[i].isEmpty()) {
      subscriptions_[i] = topic;
      return true;
    }
  }
  return false;
}

bool PlatformDriver::removeSubscription_(const char* topic) {
  if (topic == nullptr) return false;
  bool removed = false;
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) {
    if (subscriptions_[i] == topic) {
      subscriptions_[i] = "";
      removed = true;
    }
  }
  return removed;
}

bool PlatformDriver::restoreSubscriptions_() {
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) {
    if (!subscriptions_[i].isEmpty() &&
        !mqttClient_.subscribe(subscriptions_[i].c_str())) {
      return false;
    }
  }
  return true;
}

void PlatformDriver::setMqttCallback(MqttMessageCallback callback) {
  callback_ = callback;
}

DriverStatus PlatformDriver::subscribeMqttAttributes() {
  return subscribeMqtt(ATTRIBUTES_TOPIC);
}

DriverStatus PlatformDriver::subscribeMqttRpc() {
  return subscribeMqtt(RPC_REQUEST_TOPIC);
}

DriverStatus PlatformDriver::sendMqttRpcResponse(unsigned int requestId,
                                                  const String& jsonPayload) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (requestId == 0 || jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  String topic = "v1/devices/me/rpc/response/";
  topic += String(requestId);
  return publishMqtt(topic.c_str(), jsonPayload);
}

DriverStatus PlatformDriver::sendMqttRpcResponse(unsigned int requestId,
                                                  const JsonPayload& payload) {
  if (!initialized_) return DriverStatus::NotInitialized;
  if (requestId == 0 || !jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendMqttRpcResponse(requestId, payload.toString());
}

unsigned int PlatformDriver::rpcRequestIdFromTopic(const char* topic) {
  static const char* prefix = "v1/devices/me/rpc/request/";
  if (topic == nullptr) return 0;
  const size_t prefixLength = strlen(prefix);
  if (strncmp(topic, prefix, prefixLength) != 0) return 0;

  const char* idPart = topic + prefixLength;
  if (*idPart == '\0') return 0;
  for (const char* c = idPart; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') return 0;
  }
  const unsigned long value = strtoul(idPart, nullptr, 10);
  return value > 0 && value <= 0xFFFFFFFFUL ? static_cast<unsigned int>(value)
                                             : 0;
}

void PlatformDriver::handleMessage_(char* topic, byte* payload,
                                    unsigned int length) {
  if (callback_ != nullptr) callback_(topic, payload, length);
}

void PlatformDriver::loop() {
  if (initialized_) mqttClient_.loop();
}
