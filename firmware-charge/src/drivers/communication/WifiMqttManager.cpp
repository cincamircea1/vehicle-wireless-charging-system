#include "WifiMqttManager.h"

MqttCallback WifiMqttManager::_userCallback = nullptr;

void WifiMqttManager::begin() {
    connectWiFi();
    _mqttClient.setClient(_wifiClient);
    _wifiClient.setInsecure();
    _mqttClient.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT);
    _mqttClient.setCallback(onMqttMessage);
    connectMqtt();
}

bool WifiMqttManager::ensureConnected() {
    // ── WiFi check ─────────────────────────────────────────────────────
    if (WiFi.status() != WL_CONNECTED) {
        if (_wifiConnected) {
            Serial.println("[WiFi] Disconnected — reconnecting...");
            _wifiConnected = false;
        }
        uint32_t now = millis();
        if (now - _lastReconnectAttempt >= RECONNECT_MS) {
            _lastReconnectAttempt = now;
            connectWiFi();
        }
        return false;
    }

    // ── MQTT check ─────────────────────────────────────────────────────
    if (!_mqttClient.connected()) {
        uint32_t now = millis();
        if (now - _lastReconnectAttempt >= RECONNECT_MS) {
            _lastReconnectAttempt = now;
            connectMqtt();
        }
        return false;
    }

    _mqttClient.loop();  // process one incoming MQTT packet
    // Drain any additional queued messages
    for (int i = 0; i < 5 && _mqttClient.loop(); i++) { }
    return true;
}

bool WifiMqttManager::publishStatus(const char* jsonPayload) {
    if (!_mqttClient.connected()) return false;
    return _mqttClient.publish(MQTT_TOPIC_STATUS, jsonPayload);
}

void WifiMqttManager::subscribe(const char* topic) {
    if (_mqttClient.connected()) {
        _mqttClient.subscribe(topic);
        Serial.printf("[MQTT] Subscribed to %s\n", topic);
    }
}

void WifiMqttManager::onMqttMessage(char* topic, byte* payload, unsigned int length) {
    char buf[128];
    unsigned int len = length < sizeof(buf) - 1 ? length : sizeof(buf) - 1;
    memcpy(buf, payload, len); buf[len] = '\0';
    if (_userCallback) _userCallback(topic, buf);
}

// ─── Private ──────────────────────────────────────────────────────────────

void WifiMqttManager::connectWiFi() {
    if (WiFi.status() == WL_CONNECTED) {
        _wifiConnected = true;
        return;
    }

    Serial.printf("[WiFi] Connecting to %s...\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_TIMEOUT_MS) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        _wifiConnected = true;
        Serial.printf("[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("[WiFi] Connection FAILED — will retry");
    }
}

void WifiMqttManager::connectMqtt() {
    if (_mqttClient.connected()) return;

    Serial.printf("[MQTT] Connecting to %s:%d (TLS)...\n", MQTT_BROKER_HOST, MQTT_BROKER_PORT);

    if (_mqttClient.connect(MQTT_CLIENT_ID, MQTT_USERNAME, MQTT_PASSWORD)) {
        Serial.println("[MQTT] Connected!");
        // Re-subscribe to all topics after reconnect
        _mqttClient.subscribe("smart-parking/spot/1/status");
        _mqttClient.subscribe("smart-parking/spot/2/status");
        _mqttClient.subscribe("smart-parking/car-count");
        Serial.println("[MQTT] Re-subscribed to all topics");
    } else {
        Serial.printf("[MQTT] Connection FAILED (rc=%d) — will retry\n", _mqttClient.state());
    }
}
