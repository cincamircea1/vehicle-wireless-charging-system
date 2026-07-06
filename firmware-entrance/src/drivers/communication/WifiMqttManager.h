#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>
#include "../../config/secrets.h"

// ============================================================================
//  WifiMqttManager — WiFi + MQTT for entrance/exit boards
//  Publishes spot status + car count.  Subscribes to car-count for sync.
// ============================================================================

typedef void (*MqttCallback)(const char* topic, const char* payload);

class WifiMqttManager {
public:
    void begin();

    /// Maintain WiFi + MQTT connection. Returns true if ready to publish.
    bool ensureConnected();

    /// Publish a payload to the status topic.
    bool publishStatus(const char* jsonPayload);

    /// Publish car count to the dedicated count topic.
    bool publishCarCount(int16_t count);

    /// Subscribe to a topic with a callback for incoming messages.
    void subscribe(const char* topic, MqttCallback callback);

    bool isConnected() { return _mqttClient.connected(); }

private:
    WiFiClientSecure _wifiClient;
    PubSubClient     _mqttClient;
    bool             _wifiConnected = false;

    static constexpr uint32_t WIFI_TIMEOUT_MS = 15000;
    static constexpr uint32_t RECONNECT_MS    = 10000;
    uint32_t _lastReconnectAttempt = 0;

    static MqttCallback _userCallback;

    void connectWiFi();
    void connectMqtt();
    static void onMqttMessage(char* topic, byte* payload, unsigned int length);
};
