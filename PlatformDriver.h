
#ifndef PLATFORM_DRIVER_H
#define PLATFORM_DRIVER_H

#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>


// -------------------- HTTP Configuration --------------------

struct HTTPConfig {

    const char* serverAddress;
    int port;
    const char* deviceToken;
    unsigned long timeout;
    const char* rootCACertificate;

};


// -------------------- MQTT Configuration --------------------

struct MQTTConfig {

    const char* brokerAddress;
    int port;
    const char* deviceToken;
    const char* clientID;
    int keepAlive;
    const char* rootCACertificate;

};


// -------------------- MQTT Callback --------------------

// Function type used to pass received MQTT messages
// from PlatformDriver to the main program.

using MqttMessageCallback =
    void (*)(const char* topic,
             const byte* payload,
             unsigned int length);


// -------------------- Platform Driver --------------------

class PlatformDriver {

public:

    // Constructor
    PlatformDriver(
        const HTTPConfig& httpConfig,
        const MQTTConfig& mqttConfig
    );


    // -------------------- HTTP Communication --------------------

    // Send telemetry data using HTTPS
    bool sendHttpTelemetry(const String& jsonPayload);


    // -------------------- MQTT Connection --------------------

    // Connect to the MQTT broker using TLS
    bool connectMQTT();

    // Check MQTT connection status
    bool isMQTTConnected();


    // -------------------- MQTT Communication --------------------

    // Send telemetry data to the standard ThingsBoard topic
    bool sendMqttTelemetry(const String& jsonPayload);

    // Publish a message to a specified MQTT topic
    bool publishMQTT(
        const char* topic,
        const String& payload
    );

    // Subscribe to a specified MQTT topic
    bool subscribeMQTT(const char* topic);


    // -------------------- RPC Communication --------------------

    // Subscribe to ThingsBoard RPC requests
    bool subscribeMqttRPC();

    // Send a response to an RPC request
    bool sendMqttRPCResponse(
        unsigned int requestId,
        const String& jsonPayload
    );


    // -------------------- MQTT Callback --------------------

    // Set the function that receives incoming MQTT messages
    void setMQTTCallback(MqttMessageCallback callback);


    // -------------------- Main Loop --------------------

    // Process incoming MQTT messages
    // Must be called repeatedly inside the main loop
    void loop();


private:

    // -------------------- Configuration --------------------

    HTTPConfig httpConfig_;
    MQTTConfig mqttConfig_;


    // -------------------- Secure Network Clients --------------------

    // Secure client used for HTTPS communication
    WiFiClientSecure httpSecureClient_;

    // Secure client used for MQTTS communication
    WiFiClientSecure mqttSecureClient_;


    // -------------------- Communication Objects --------------------

    HTTPClient httpClient_;

    PubSubClient mqttClient_;


    // -------------------- MQTT Callback --------------------

    // Stores the callback function provided by the main program
    MqttMessageCallback mqttCallback_;


    // Handles incoming MQTT messages internally
    void handleMQTTMessage(
        char* topic,
        byte* payload,
        unsigned int length
    );

};

#endif
