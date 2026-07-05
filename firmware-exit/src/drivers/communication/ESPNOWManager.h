#pragma once

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "ESPNOWProtocol.h"
#include "../../config/secrets.h"

// ============================================================================
//  ESPNOWManager — ESP-NOW communication driver for firmware-exit
//
//  Role: ROLE_EXIT
//  Peers: entrance (MSG_CAR_PASSED bidirectional), charge (MSG_STATUS outgoing)
//  Receives: MSG_CAR_PASSED from entrance, MSG_CHARGE_STATE from charge (optional)
//  Sends: MSG_CAR_PASSED to entrance, MSG_STATUS to charge
// ============================================================================

class ESPNOWManager {
public:
    struct RxMessage {
        uint8_t       senderMac[6];
        ESPNOWMessage msg;
    };

    ESPNOWManager();
    ~ESPNOWManager();

    /// Initialise WiFi STA, ESP-NOW, register peers and callbacks.
    bool begin();

    /// Process all queued received messages.  Call from espnowTask loop.
    int  processReceivedMessages();

    /// Send car-passed notification to entrance.
    bool sendCarPassed(CarDirection dir, int16_t newCount);

    /// Send parking spot status to charge.
    bool sendStatus(const StatusPayload& payload);

    /// Get queue handle.
    QueueHandle_t getRxQueue() const { return _rxQueue; }

private:
    QueueHandle_t _rxQueue;
    bool          _initialised;

    uint8_t _macEntrance[6];
    uint8_t _macCharge[6];

    static void onDataRecv(const uint8_t* mac, const uint8_t* data, int len);
    static void onDataSent(const uint8_t* mac, esp_now_send_status_t status);

    static ESPNOWManager* _instance;

    void handleReceivedMessage(const uint8_t* mac, const uint8_t* data, int len);
    bool addPeer(const uint8_t* mac);
};
