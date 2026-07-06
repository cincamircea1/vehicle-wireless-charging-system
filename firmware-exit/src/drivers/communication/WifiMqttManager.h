#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>
#include "../../config/secrets.h"

typedef void (*MqttCallback)(const char* topic, const char* payload);

class WifiMqttManager {
public:
    void begin();
    bool ensureConnected();
    bool publishStatus(const char* jsonPayload);
    bool publishCarCount(int16_t count);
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
