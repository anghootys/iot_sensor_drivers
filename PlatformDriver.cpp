#include "PlatformDriver.h"
#include <WiFi.h>
#include <string.h>

// -------------------- ThingsBoard topics and helpers --------------------

namespace {

const char* TELEMETRY_TOPIC = "v1/devices/me/telemetry";
const char* ATTRIBUTES_TOPIC = "v1/devices/me/attributes";
const char* RPC_REQUEST_TOPIC = "v1/devices/me/rpc/request/+";

// Room for larger telemetry payloads than PubSubClient's default 256 bytes.
const uint16_t MQTT_BUFFER_SIZE = 1024;

bool hasText(const char* value) {
  return value != nullptr && value[0] != '\0';
}

bool validPort(int port) { return port > 0 && port <= 65535; }

bool jsonReady(const JsonPayload& payload) {
  return payload.isValid() && !payload.isEmpty();
}

// URL-encode a path segment or query value without relying on a web library.
String urlEncode(const char* value) {
  static const char* HEX = "0123456789ABCDEF";
  String encoded;
  if (value == nullptr) return encoded;

  const unsigned char* p = reinterpret_cast<const unsigned char*>(value);
  while (*p != '\0') {
    const unsigned char c = *p;
    const bool unreserved = (c >= 'a' && c <= 'z') ||
                            (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '-' || c == '_' ||
                            c == '.' || c == '~';
    if (unreserved) {
      encoded += static_cast<char>(c);
    } else {
      encoded += "%";
      encoded += HEX[(c >> 4) & 0x0F];
      encoded += HEX[c & 0x0F];
    }
    ++p;
  }
  return encoded;
}

unsigned long longPollTimeout(unsigned long timeoutMs) {
  // Leave time for the long-poll response to travel back to the ESP32.
  if (timeoutMs == 0) return 0;
  if (timeoutMs > 60535UL) return 65535UL;
  return timeoutMs + 5000UL;
}

}  // namespace

// -------------------- Setup --------------------

DriverStatus PlatformDriver::begin(const PlatformConfig& config) {
  HTTPConfig http;
  MQTTConfig mqtt;

  http.serverAddress = config.enableHttp ? config.serverAddress : "";
  http.port = config.httpPort;
  http.deviceToken = config.accessToken;
  // Access-token devices can use the same value for MQTT and HTTP. MQTT
  // Basic devices must provide accessToken separately for their HTTP API.
  if (!hasText(http.deviceToken) && !hasText(config.password)) {
    http.deviceToken = config.username;
  }
  http.rootCACertificate = config.rootCACertificate;
  http.timeoutMs = config.httpTimeoutMs;
  http.useTls = config.useTls;
  http.debug = config.debug;

  mqtt.brokerAddress = config.enableMqtt ? config.serverAddress : "";
  mqtt.port = config.mqttPort;
  mqtt.deviceToken = config.accessToken;
  mqtt.clientID = config.clientID;
  mqtt.keepAliveSeconds = config.keepAliveSeconds;
  mqtt.rootCACertificate = config.rootCACertificate;
  mqtt.useTls = config.useTls;
  mqtt.debug = config.debug;
  mqtt.username = config.username;
  mqtt.password = config.password;

  return begin(http, mqtt);
}

DriverStatus PlatformDriver::begin(const HTTPConfig& httpConfig,
                                   const MQTTConfig& mqttConfig) {
  httpEnabled_ = false;
  mqttEnabled_ = false;
  httpConfig_ = httpConfig;
  mqttConfig_ = mqttConfig;

  // An empty address disables a transport; a configured transport must
  // otherwise be complete, including credentials and TLS material.
  if (hasText(httpConfig.serverAddress)) {
    if (!hasText(httpConfig.deviceToken) || !validPort(httpConfig.port) ||
        httpConfig.timeoutMs == 0 ||
        (httpConfig.useTls && !hasText(httpConfig.rootCACertificate))) {
      if (httpConfig.debug) Serial.println("[HTTP] Invalid configuration");
      return DriverStatus::InvalidConfig;
    }
    httpEnabled_ = true;
  }

  const char* mqttUsername = hasText(mqttConfig.username)
                                 ? mqttConfig.username
                                 : mqttConfig.deviceToken;
  if (hasText(mqttConfig.brokerAddress)) {
    if (!hasText(mqttUsername) || !validPort(mqttConfig.port) ||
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

  // Install the CA once for each secure client. In particular, HTTP needs
  // its own secure client; sharing the MQTT certificate setting is not enough.
  if (httpEnabled_ && httpConfig_.useTls) {
    httpSecureClient_.setCACert(httpConfig_.rootCACertificate);
  }

  // PubSubClient keeps a reference to the client, so pick plain or TLS
  // here, before any connection attempt.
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

// -------------------- HTTP request plumbing --------------------

String PlatformDriver::httpUrl_(const String& resource) const {
  String url = httpConfig_.useTls ? "https://" : "http://";
  url += httpConfig_.serverAddress;
  url += ":";
  url += String(httpConfig_.port);
  url += "/api/v1/";
  url += urlEncode(httpConfig_.deviceToken);
  url += "/";
  url += resource;
  return url;
}

HttpOutput PlatformDriver::performHttpRequest_(const char* method,
                                                const String& resource,
                                                const String& payload,
                                                unsigned long timeoutMs,
                                                bool writeOperation) {
  HttpOutput output;
  if (!httpEnabled_) {
    output.status = DriverStatus::NotInitialized;
    return output;
  }
  if (WiFi.status() != WL_CONNECTED) {
    if (httpConfig_.debug) Serial.println("[HTTP] WiFi is not connected");
    output.status = DriverStatus::ReadError;
    return output;
  }

  if (timeoutMs == 0) timeoutMs = httpConfig_.timeoutMs;
  // HTTPClient::setTimeout takes a 16-bit value on some core versions.
  const uint16_t timeout =
      timeoutMs > 65535UL ? 65535 : static_cast<uint16_t>(timeoutMs);
  httpClient_.setTimeout(timeout);

  const String url = httpUrl_(resource);
  const bool started = httpConfig_.useTls
                           ? httpClient_.begin(httpSecureClient_, url)
                           : httpClient_.begin(httpPlainClient_, url);
  if (!started) {
    if (httpConfig_.debug) Serial.println("[HTTP] Could not open the connection");
    output.status = DriverStatus::ReadError;
    return output;
  }

  httpClient_.addHeader("Content-Type", "application/json");
  httpClient_.addHeader("Accept", "application/json");

  int responseCode = -1;
  if (strcmp(method, "GET") == 0) {
    responseCode = httpClient_.GET();
  } else if (strcmp(method, "POST") == 0) {
    responseCode = httpClient_.POST(payload);
  } else {
    httpClient_.end();
    output.status = DriverStatus::InvalidConfig;
    return output;
  }

  // Read the body before ending the HTTP connection.
  output.body = httpClient_.getString();
  output.responseCode = responseCode;
  httpClient_.end();

  const bool accepted = responseCode >= 200 && responseCode < 300;
  if (responseCode < 0) {
    output.status = DriverStatus::ReadError;
  } else if (accepted) {
    // A successful GET with no body is a normal no-data result (for
    // example, a long poll that timed out). Writes still report Ok on 2xx.
    output.status = !writeOperation && output.body.isEmpty()
                        ? DriverStatus::NoData
                        : DriverStatus::Ok;
  } else {
    output.status = writeOperation ? DriverStatus::WriteError
                                   : DriverStatus::ReadError;
  }

  if (httpConfig_.debug) {
    Serial.printf("[HTTP] %s response: %d\n", method, responseCode);
  }
  return output;
}

// -------------------- HTTP sending --------------------

DriverStatus PlatformDriver::sendHttpTelemetry(const String& jsonPayload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  const HttpOutput output = performHttpRequest_("POST", "telemetry", jsonPayload,
                                                 httpConfig_.timeoutMs, true);
  return output.status;
}

DriverStatus PlatformDriver::sendHttpTelemetry(const JsonPayload& payload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendHttpTelemetry(payload.toString());
}

DriverStatus PlatformDriver::sendHttpAttributes(const String& jsonPayload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  const HttpOutput output = performHttpRequest_("POST", "attributes", jsonPayload,
                                                 httpConfig_.timeoutMs, true);
  return output.status;
}

DriverStatus PlatformDriver::sendHttpAttributes(const JsonPayload& payload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendHttpAttributes(payload.toString());
}

// -------------------- HTTP receiving --------------------

HttpOutput PlatformDriver::receiveHttpAttributes(const char* clientKeys,
                                                  const char* sharedKeys) {
  String resource = "attributes";
  bool hasQuery = false;
  if (hasText(clientKeys)) {
    resource += "?clientKeys=";
    resource += urlEncode(clientKeys);
    hasQuery = true;
  }
  if (hasText(sharedKeys)) {
    resource += hasQuery ? "&sharedKeys=" : "?sharedKeys=";
    resource += urlEncode(sharedKeys);
  }
  return performHttpRequest_("GET", resource, "", httpConfig_.timeoutMs, false);
}

HttpOutput PlatformDriver::receiveHttpAttributeUpdates(unsigned long timeoutMs) {
  String resource = "attributes/updates";
  if (timeoutMs > 0) {
    resource += "?timeout=";
    resource += String(timeoutMs);
  }
  unsigned long requestTimeout = longPollTimeout(timeoutMs);
  if (requestTimeout < httpConfig_.timeoutMs) {
    requestTimeout = httpConfig_.timeoutMs;
  }
  return performHttpRequest_("GET", resource, "", requestTimeout, false);
}

HttpOutput PlatformDriver::receiveHttpRpc(unsigned long timeoutMs) {
  String resource = "rpc";
  if (timeoutMs > 0) {
    resource += "?timeout=";
    resource += String(timeoutMs);
  }
  unsigned long requestTimeout = longPollTimeout(timeoutMs);
  if (requestTimeout < httpConfig_.timeoutMs) {
    requestTimeout = httpConfig_.timeoutMs;
  }
  return performHttpRequest_("GET", resource, "", requestTimeout, false);
}

DriverStatus PlatformDriver::sendHttpRpcResponse(unsigned int requestId,
                                                  const String& jsonPayload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (requestId == 0 || jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  String resource = "rpc/";
  resource += String(requestId);
  const HttpOutput output = performHttpRequest_("POST", resource, jsonPayload,
                                                 httpConfig_.timeoutMs, true);
  return output.status;
}

DriverStatus PlatformDriver::sendHttpRpcResponse(unsigned int requestId,
                                                  const JsonPayload& payload) {
  if (!httpEnabled_) return DriverStatus::NotInitialized;
  if (requestId == 0 || !jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendHttpRpcResponse(requestId, payload.toString());
}

// -------------------- MQTT connection --------------------

DriverStatus PlatformDriver::connectMqtt() {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (mqttClient_.connected()) return DriverStatus::Ok;
  if (WiFi.status() != WL_CONNECTED) {
    if (mqttConfig_.debug) Serial.println("[MQTT] WiFi is not connected");
    return DriverStatus::ReadError;
  }

  mqttClient_.setServer(mqttConfig_.brokerAddress, mqttConfig_.port);
  mqttClient_.setKeepAlive(static_cast<uint16_t>(mqttConfig_.keepAliveSeconds));

  // MQTT Basic uses username/password. Access-token devices use the token
  // as the username and omit the password argument when it is empty.
  const char* username = hasText(mqttConfig_.username)
                             ? mqttConfig_.username
                             : mqttConfig_.deviceToken;
  const char* password = hasText(mqttConfig_.password)
                             ? mqttConfig_.password
                             : nullptr;
  const char* clientId = hasText(mqttConfig_.clientID)
                             ? mqttConfig_.clientID
                             : username;
  if (!mqttClient_.connect(clientId, username, password)) {
    if (mqttConfig_.debug) {
      Serial.printf("[MQTT] Connect failed, state: %d\n", mqttClient_.state());
    }
    return DriverStatus::ReadError;
  }

  // The broker drops subscriptions when a session ends, so restore the
  // remembered topics on every fresh connection.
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

bool PlatformDriver::isMqttConnected() {
  return mqttEnabled_ && mqttClient_.connected();
}

void PlatformDriver::disconnectMqtt() {
  if (!mqttEnabled_) return;
  if (mqttConfig_.debug && mqttClient_.connected()) {
    Serial.println("[MQTT] Closing the connection");
  }
  mqttClient_.disconnect();
}

// -------------------- MQTT publishing --------------------

DriverStatus PlatformDriver::sendMqttTelemetry(const String& jsonPayload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  return publishMqtt(TELEMETRY_TOPIC, jsonPayload);
}

DriverStatus PlatformDriver::sendMqttTelemetry(const JsonPayload& payload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendMqttTelemetry(payload.toString());
}

DriverStatus PlatformDriver::sendMqttAttributes(const String& jsonPayload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  return publishMqtt(ATTRIBUTES_TOPIC, jsonPayload);
}

DriverStatus PlatformDriver::sendMqttAttributes(const JsonPayload& payload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendMqttAttributes(payload.toString());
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

DriverStatus PlatformDriver::publishMqtt(const char* topic,
                                         const JsonPayload& payload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (!jsonReady(payload)) return DriverStatus::InvalidConfig;
  return publishMqtt(topic, payload.toString());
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
  // Forget the topic first, so a reconnect does not restore it.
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
    if (subscriptions_[i] == topic) return true;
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
  return subscribeMqtt(ATTRIBUTES_TOPIC);
}

DriverStatus PlatformDriver::subscribeMqttRpc() {
  return subscribeMqtt(RPC_REQUEST_TOPIC);
}

DriverStatus PlatformDriver::sendMqttRpcResponse(unsigned int requestId,
                                                  const String& jsonPayload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (requestId == 0 || jsonPayload.isEmpty()) return DriverStatus::InvalidConfig;
  String responseTopic = "v1/devices/me/rpc/response/";
  responseTopic += String(requestId);
  return publishMqtt(responseTopic.c_str(), jsonPayload);
}

DriverStatus PlatformDriver::sendMqttRpcResponse(unsigned int requestId,
                                                  const JsonPayload& payload) {
  if (!mqttEnabled_) return DriverStatus::NotInitialized;
  if (requestId == 0 || !jsonReady(payload)) return DriverStatus::InvalidConfig;
  return sendMqttRpcResponse(requestId, payload.toString());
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
  if (mqttEnabled_) mqttClient_.loop();
}
