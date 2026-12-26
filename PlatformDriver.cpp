
#include "PlatformDriver.h"
#include <WiFi.h>

// -------------------- MQTT Topics --------------------

namespace {

    const char* TELEMETRY_TOPIC =
        "v1/devices/me/telemetry";

    const char* RPC_REQUEST_TOPIC =
        "v1/devices/me/rpc/request/+";

    const uint16_t MQTT_BUFFER_SIZE = 1024;


    // Check whether a configuration string is valid
    bool hasText(const char* value) {

        return value != nullptr && value[0] != '\0';

    }

}


// -------------------- Constructor --------------------

PlatformDriver::PlatformDriver(
    const HTTPConfig& httpConfig,
    const MQTTConfig& mqttConfig
)
    : httpConfig_(httpConfig),
      mqttConfig_(mqttConfig),
      httpSecureClient_(),
      mqttSecureClient_(),
      httpClient_(),
      mqttClient_(mqttSecureClient_),
      mqttCallback_(nullptr)
{

    // Set the MQTT callback handler
    mqttClient_.setCallback(
        [this](char* topic, byte* payload, unsigned int length) {

            handleMQTTMessage(topic, payload, length);

        }
    );

    // Increase the MQTT packet buffer size
    mqttClient_.setBufferSize(MQTT_BUFFER_SIZE);

}


// -------------------- HTTP Communication --------------------

bool PlatformDriver::sendHttpTelemetry(
    const String& jsonPayload
) {

    // Check WiFi connection
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }

    // Validate HTTP configuration
    if (!hasText(httpConfig_.serverAddress) ||
        !hasText(httpConfig_.deviceToken) ||
        !hasText(httpConfig_.rootCACertificate) ||
        httpConfig_.port <= 0 ||
        httpConfig_.port > 65535) {

        return false;
    }

    // Configure the CA certificate for HTTPS
    httpSecureClient_.setCACert(
        httpConfig_.rootCACertificate
    );

    // Build the ThingsBoard telemetry URL
    String url = "https://";
    url += httpConfig_.serverAddress;
    url += ":";
    url += String(httpConfig_.port);
    url += "/api/v1/";
    url += httpConfig_.deviceToken;
    url += "/telemetry";

    // Set HTTP timeout
    if (httpConfig_.timeout > 0) {

        uint16_t timeoutMs =
            (httpConfig_.timeout > 65535UL)
            ? 65535
            : static_cast<uint16_t>(httpConfig_.timeout);

        httpClient_.setTimeout(timeoutMs);

    }

    // Start the HTTPS connection
    if (!httpClient_.begin(httpSecureClient_, url)) {
        return false;
    }

    // Set JSON content type
    httpClient_.addHeader(
        "Content-Type",
        "application/json"
    );

    // Send telemetry data
    int responseCode = httpClient_.POST(jsonPayload);

    // Close the HTTP connection
    httpClient_.end();

    // Check whether the request was successful
    return responseCode >= 200 && responseCode < 300;

}


// -------------------- MQTT Connection --------------------

bool PlatformDriver::connectMQTT() {

    // Return if MQTT is already connected
    if (mqttClient_.connected()) {
        return true;
    }

    // Check WiFi connection
    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }

    // Validate MQTT configuration
    if (!hasText(mqttConfig_.brokerAddress) ||
        !hasText(mqttConfig_.deviceToken) ||
        !hasText(mqttConfig_.clientID) ||
        !hasText(mqttConfig_.rootCACertificate) ||
        mqttConfig_.port <= 0 ||
        mqttConfig_.port > 65535 ||
        mqttConfig_.keepAlive <= 0 ||
        mqttConfig_.keepAlive > 65535) {

        return false;
    }

    // Configure the CA certificate for MQTTS
    mqttSecureClient_.setCACert(
        mqttConfig_.rootCACertificate
    );

    // Configure MQTT broker
    mqttClient_.setServer(
        mqttConfig_.brokerAddress,
        mqttConfig_.port
    );

    // Set MQTT keep-alive interval
    mqttClient_.setKeepAlive(
        static_cast<uint16_t>(mqttConfig_.keepAlive)
    );

    // Connect using the device access token
    return mqttClient_.connect(
        mqttConfig_.clientID,
        mqttConfig_.deviceToken,
        ""
    );

}


// -------------------- MQTT Connection Status --------------------

bool PlatformDriver::isMQTTConnected() {

    return mqttClient_.connected();

}


// -------------------- MQTT Communication --------------------

bool PlatformDriver::sendMqttTelemetry(
    const String& jsonPayload
) {

    // Publish telemetry to the standard ThingsBoard topic
    return publishMQTT(
        TELEMETRY_TOPIC,
        jsonPayload
    );

}


bool PlatformDriver::publishMQTT(
    const char* topic,
    const String& payload
) {

    // Check MQTT connection
    if (!mqttClient_.connected()) {
        return false;
    }

    // Validate topic
    if (!hasText(topic)) {
        return false;
    }

    // Publish the message
    return mqttClient_.publish(
        topic,
        payload.c_str()
    );

}


bool PlatformDriver::subscribeMQTT(
    const char* topic
) {

    // Check MQTT connection
    if (!mqttClient_.connected()) {
        return false;
    }

    // Validate topic
    if (!hasText(topic)) {
        return false;
    }

    // Subscribe to the requested topic
    return mqttClient_.subscribe(topic);

}


// -------------------- RPC Communication --------------------

bool PlatformDriver::subscribeMqttRPC() {

    // Subscribe to server-side RPC requests
    return subscribeMQTT(RPC_REQUEST_TOPIC);

}


bool PlatformDriver::sendMqttRPCResponse(
    unsigned int requestId,
    const String& jsonPayload
) {

    // Build the RPC response topic
    String responseTopic =
        "v1/devices/me/rpc/response/";

    responseTopic += String(requestId);

    // Publish the RPC response
    return publishMQTT(
        responseTopic.c_str(),
        jsonPayload
    );

}


// -------------------- MQTT Callback --------------------

void PlatformDriver::setMQTTCallback(
    MqttMessageCallback callback
) {

    mqttCallback_ = callback;

}


// -------------------- Internal MQTT Message Handler --------------------

void PlatformDriver::handleMQTTMessage(
    char* topic,
    byte* payload,
    unsigned int length
) {

    // Check whether a callback has been registered
    if (mqttCallback_ == nullptr) {
        return;
    }

    // Pass the received message to the main program
    mqttCallback_(
        topic,
        payload,
        length
    );

}


// -------------------- MQTT Loop --------------------

void PlatformDriver::loop() {

    // Process incoming MQTT messages
    if (mqttClient_.connected()) {

        mqttClient_.loop();

    }

}
