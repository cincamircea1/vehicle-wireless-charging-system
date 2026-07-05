#pragma once

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "ESPNOWProtocol.h"
#include "../../config/secrets.h"

// ============================================================================
//  ESPNOWManager — ESP-NOW communication driver for firmware-charge
//
//  Role: ROLE_CHARGE
//  Peers: entrance (receives MSG_STATUS padId=0), exit (receives MSG_STATUS padId=1)
//  Sends: MSG_CHARGE_STATE (optional, to both peers)
// ============================================================================

class ESPNOWManager {
public:
    /// Queue message for processing by the espnowTask.
    /// Contains a copy of the raw ESPNOWMessage + sender MAC.
    struct RxMessage {
        uint8_t       senderMac[6];
        ESPNOWMessage msg;
    };

    ESPNOWManager();
    ~ESPNOWManager();

    /// Initialise WiFi STA, ESP-NOW, register peers and callbacks.
    /// Returns true on success.
    bool begin();

    /// Process all queued received messages.  Call from espnowTask loop.
    /// Returns number of messages processed.
    int  processReceivedMessages();

    /// Send charge state update to a specific peer (entrance or exit).
    /// Returns true if queued successfully.
    bool sendChargeState(uint8_t peerMac[6], const ChargeStatePayload& payload);

    /// Check if a peer is currently reachable.
    bool isPeerOnline(uint8_t peerMac[6]);

    /// Get queue handle for task notification.
    QueueHandle_t getRxQueue() const { return _rxQueue; }

private:
    QueueHandle_t _rxQueue;
    bool          _initialised;

    // Peer MACs (from secrets.h)
    uint8_t _macEntrance[6];
    uint8_t _macExit[6];

    // Static callbacks (ESP-NOW requires C-linkage or static methods)
    static void onDataRecv(const uint8_t* mac, const uint8_t* data, int len);
    static void onDataSent(const uint8_t* mac, esp_now_send_status_t status);

    // Singleton for callback routing
    static ESPNOWManager* _instance;

    void handleReceivedMessage(const uint8_t* mac, const uint8_t* data, int len);
    bool addPeer(const uint8_t* mac);
};
