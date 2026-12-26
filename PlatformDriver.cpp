#include "PlatformDriver.h"
#include <WiFi.h>

// -------------------- MQTT topics --------------------

namespace {

const char* TELEMETRY_TOPIC = "v1/devices/me/telemetry";
const char* RPC_REQUEST_TOPIC = "v1/devices/me/rpc/request/+";

// Room for larger telemetry payloads than PubSubClient's default 256 bytes.
const uint16_t MQTT_BUFFER_SIZE = 1024;

// True when a configuration string is present and non-empty.
bool hasText(const char* value) {
  return value != nullptr && value[0] != '\0';
}

bool validPort(int port) {
  return port > 0 && port <= 65535;
}

}  // namespace

// -------------------- Setup --------------------

DriverStatus PlatformDriver::begin(const HTTPConfig& httpConfig,
                                   const MQTTConfig& mqttConfig) {
  httpEnabled_ = false;
  mqttEnabled_ = false;
  httpConfig_ = httpConfig;
  mqttConfig_ = mqttConfig;

  // An empty address disables a transport; a transport that is configured
  // must otherwise be complete, e.g. TLS needs a CA certificate.
  if (hasText(httpConfig.serverAddress)) {
    if (!hasText(httpConfig.deviceToken) || !validPort(httpConfig.port) ||
        (httpConfig.useTls && !hasText(httpConfig.rootCACertificate))) {
      if (httpConfig.debug) Serial.println("[HTTP] Invalid configuration");
      return DriverStatus::InvalidConfig;
    }
    httpEnabled_ = true;
  }
  if (hasText(mqttConfig.brokerAddress)) {
    if (!hasText(mqttConfig.deviceToken) || !validPort(mqttConfig.port) ||
        mqttConfig.keepAliveSeconds <= 0 ||
        mqttConfig.keepAliveSeconds > 65535 ||
        (mqttConfig.useTls && !hasText(mqttConfig.rootCACertificate))) {
      if (mqttConfig.debug) Serial.println("[MQTT] Invalid configuration");
      return DriverStatus::InvalidConfig;
    }
    mqttEnabled_ = true;
  }

  if (!httpEnabled_ && !mqttEnabled_) {
    Serial.println("[Platform] No transport configured");
    return DriverStatus::InvalidConfig;
  }

  // PubSubClient keeps a reference to the client, so pick plain or TLS
  // here, before any connection attempt. The CA certificate is installed
  // once instead of on every connect.
  if (mqttEnabled_) {
    if (mqttConfig_.useTls) {
      mqttSecureClient_.setCACert(mqttConfig_.rootCACertificate);
      mqttClient_.setClient(mqttSecureClient_);
    } else {
      mqttClient_.setClient(mqttPlainClient_);
    }
    mqttClient_.setCallback(
        [this](char* topic, byte* payload, unsigned int length) {
          handleMqttMessage_(topic, payload, length);
        });
    mqttClient_.setBufferSize(MQTT_BUFFER_SIZE);
  }

  if (httpConfig_.debug) Serial.println("[HTTP] Initialized");
  if (mqttConfig_.debug) Serial.println("[MQTT] Initialized");
  return DriverStatus::Ok;
}

// -------------------- HTTP --------------------

DriverStatus PlatformDriver::sendHttpTelemetry(const String& jsonPayload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (WiFi.status() != WL_CONNECTED) {
    if (httpConfig_.debug) Serial.println("[HTTP] WiFi is not connected");
    return DriverStatus::ReadError;
  }

  String url = httpConfig_.useTls ? "https://" : "http://";
  url += httpConfig_.serverAddress;
  url += ":";
  url += String(httpConfig_.port);
  url += "/api/v1/";
  url += httpConfig_.deviceToken;
  url += "/telemetry";

  // HTTPClient::setTimeout takes a 16-bit value on some core versions, so
  // clamp rather than overflow.
  const uint16_t timeoutMs =
      (httpConfig_.timeoutMs > 65535UL) ? 65535
                                        : static_cast<uint16_t>(httpConfig_.timeoutMs);
  httpClient_.setTimeout(timeoutMs);

  bool started = httpConfig_.useTls ? httpClient_.begin(httpSecureClient_, url)
                                    : httpClient_.begin(httpPlainClient_, url);
  if (!started) {
    if (httpConfig_.debug) Serial.println("[HTTP] Could not open the connection");
    return DriverStatus::ReadError;
  }

  httpClient_.addHeader("Content-Type", "application/json");
  const int responseCode = httpClient_.POST(jsonPayload);
  httpClient_.end();

  const bool accepted = responseCode >= 200 && responseCode < 300;
  if (httpConfig_.debug) {
    Serial.printf("[HTTP] Telemetry POST: %d (%s)\n", responseCode,
                  accepted ? "accepted" : "rejected");
  }
  return accepted ? DriverStatus::Ok : DriverStatus::ReadError;
}

// -------------------- MQTT connection --------------------

DriverStatus PlatformDriver::connectMqtt() {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (mqttClient_.connected()) return DriverStatus::Ok;
  if (WiFi.status() != WL_CONNECTED) {
    if (mqttConfig_.debug) Serial.println("[MQTT] WiFi is not connected");
    return DriverStatus::ReadError;
  }

  // Setting server and keep-alive on every attempt keeps the driver
  // correct even if the sketch changed the config between calls.
  mqttClient_.setServer(mqttConfig_.brokerAddress, mqttConfig_.port);
  mqttClient_.setKeepAlive(static_cast<uint16_t>(mqttConfig_.keepAliveSeconds));

  // ThingsBoard authenticates devices with the access token as username;
  // when the sketch left the client id empty, the token works there too.
  const char* clientId = hasText(mqttConfig_.clientID) ? mqttConfig_.clientID
                                                       : mqttConfig_.deviceToken;
  if (!mqttClient_.connect(clientId, mqttConfig_.deviceToken, "")) {
    if (mqttConfig_.debug) {
      Serial.printf("[MQTT] Connect failed, state: %d\n", mqttClient_.state());
    }
    return DriverStatus::ReadError;
  }

  // The broker drops all subscriptions when a session ends, so restore
  // the remembered ones on every fresh connection.
  if (!restoreSubscriptions_()) {
    if (mqttConfig_.debug) {
      Serial.println("[MQTT] Connected, but some subscriptions failed");
    }
    return DriverStatus::WriteError;
  }

  if (mqttConfig_.debug) {
    Serial.printf("[MQTT] Connected to %s:%d as \"%s\"\n",
                  mqttConfig_.brokerAddress, mqttConfig_.port, clientId);
  }
  return DriverStatus::Ok;
}

bool PlatformDriver::isMqttConnected() const { return mqttClient_.connected(); }

void PlatformDriver::disconnectMqtt() {
  if (mqttConfig_.debug && mqttClient_.connected()) {
    Serial.println("[MQTT] Closing the connection");
  }
  mqttClient_.disconnect();
}

// -------------------- MQTT publishing --------------------

DriverStatus PlatformDriver::sendMqttTelemetry(const String& jsonPayload) {
  return publishMqtt(TELEMETRY_TOPIC, jsonPayload);
}

DriverStatus PlatformDriver::publishMqtt(const char* topic,
                                         const String& payload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (!hasText(topic)) return DriverStatus::InvalidConfig;
  if (!mqttClient_.connected()) {
    if (mqttConfig_.debug) Serial.println("[MQTT] Publish failed: not connected");
    return DriverStatus::ReadError;
  }
  if (!mqttClient_.publish(topic, payload.c_str())) {
    if (mqttConfig_.debug) Serial.printf("[MQTT] Publish to %s failed\n", topic);
    return DriverStatus::WriteError;
  }
  if (mqttConfig_.debug) {
    Serial.printf("[MQTT] Published %u bytes to %s\n",
                  static_cast<unsigned int>(payload.length()), topic);
  }
  return DriverStatus::Ok;
}

// -------------------- MQTT subscriptions --------------------

DriverStatus PlatformDriver::subscribeMqtt(const char* topic) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (!hasText(topic)) return DriverStatus::InvalidConfig;
  if (!mqttClient_.connected()) {
    if (mqttConfig_.debug) Serial.println("[MQTT] Subscribe failed: not connected");
    return DriverStatus::ReadError;
  }
  if (!mqttClient_.subscribe(topic)) {
    if (mqttConfig_.debug) Serial.printf("[MQTT] Subscribe to %s failed\n", topic);
    return DriverStatus::WriteError;
  }
  if (!storeSubscription_(topic) && mqttConfig_.debug) {
    Serial.printf("[MQTT] Subscription list is full (%u); %s will not be\n"
                  "      restored after a reconnect\n",
                  static_cast<unsigned int>(kMaxSubscriptions), topic);
  }
  if (mqttConfig_.debug) Serial.printf("[MQTT] Subscribed to %s\n", topic);
  return DriverStatus::Ok;
}

DriverStatus PlatformDriver::unsubscribeMqtt(const char* topic) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (!hasText(topic)) return DriverStatus::InvalidConfig;
  // Forget the topic first, so a reconnect does not restore a
  // subscription the sketch asked to remove.
  removeSubscription_(topic);
  if (!mqttClient_.connected()) {
    if (mqttConfig_.debug) Serial.println("[MQTT] Unsubscribe failed: not connected");
    return DriverStatus::ReadError;
  }
  if (!mqttClient_.unsubscribe(topic)) {
    if (mqttConfig_.debug) Serial.printf("[MQTT] Unsubscribe from %s failed\n", topic);
    return DriverStatus::WriteError;
  }
  if (mqttConfig_.debug) Serial.printf("[MQTT] Unsubscribed from %s\n", topic);
  return DriverStatus::Ok;
}

// -------------------- Subscription memory --------------------

bool PlatformDriver::storeSubscription_(const char* topic) {
  if (topic == nullptr) return false;
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) {
    if (subscriptions_[i] == topic) return true;  // Already tracked.
    if (subscriptions_[i].isEmpty()) {
      subscriptions_[i] = topic;
      return true;
    }
  }
  return false;  // List is full.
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
  uint8_t restored = 0;
  for (uint8_t i = 0; i < kMaxSubscriptions; ++i) {
    if (subscriptions_[i].isEmpty()) continue;
    if (!mqttClient_.subscribe(subscriptions_[i].c_str())) {
      if (mqttConfig_.debug) {
        Serial.printf("[MQTT] Could not restore subscription to %s\n",
                      subscriptions_[i].c_str());
      }
      return false;
    }
    ++restored;
  }
  if (restored > 0 && mqttConfig_.debug) {
    Serial.printf("[MQTT] Restored %u subscription(s)\n",
                  static_cast<unsigned int>(restored));
  }
  return true;
}

// -------------------- Topic helpers --------------------

unsigned int PlatformDriver::rpcRequestIdFromTopic(const char* topic) {
  static const char* prefix = "v1/devices/me/rpc/request/";
  if (topic == nullptr) return 0;
  const size_t prefixLength = strlen(prefix);
  if (strncmp(topic, prefix, prefixLength) != 0) return 0;

  // Only digits, and at least one, count as a request id.
  const char* idPart = topic + prefixLength;
  if (*idPart == '\0') return 0;
  for (const char* c = idPart; *c != '\0'; ++c) {
    if (*c < '0' || *c > '9') return 0;
  }
  const long value = atol(idPart);
  return value > 0 ? static_cast<unsigned int>(value) : 0;
}

void PlatformDriver::setMqttCallback(MqttMessageCallback callback) {
  mqttCallback_ = callback;
}

// -------------------- ThingsBoard helpers --------------------

DriverStatus PlatformDriver::subscribeMqttAttributes() {
  return subscribeMqtt("v1/devices/me/attributes");
}

DriverStatus PlatformDriver::subscribeMqttRpc() {
  return subscribeMqtt(RPC_REQUEST_TOPIC);
}

DriverStatus PlatformDriver::sendMqttRpcResponse(unsigned int requestId,
                                                 const String& jsonPayload) {
  String responseTopic = "v1/devices/me/rpc/response/";
  responseTopic += String(requestId);
  return publishMqtt(responseTopic.c_str(), jsonPayload);
}

// -------------------- Incoming messages --------------------

void PlatformDriver::handleMqttMessage_(char* topic, byte* payload,
                                        unsigned int length) {
  if (mqttCallback_ == nullptr) {
    if (mqttConfig_.debug) {
      Serial.printf("[MQTT] Message on %s, but no callback is set\n", topic);
    }
    return;
  }
  mqttCallback_(topic, payload, length);
}

// -------------------- Main loop --------------------

void PlatformDriver::loop() {
  // PubSubClient checks the connection itself; calling it while offline is
  // harmless and keeps reconnect handling in one place (connectMqtt()).
  mqttClient_.loop();
}
