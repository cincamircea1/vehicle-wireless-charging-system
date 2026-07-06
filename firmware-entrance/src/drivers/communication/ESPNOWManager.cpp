#include "ESPNOWManager.h"
#include "../../core/SharedState.h"
#include <esp_wifi.h>

// ============================================================================
//  ESPNOWManager — firmware-entrance implementation
// ============================================================================

ESPNOWManager* ESPNOWManager::_instance = nullptr;

static const uint8_t MAC_EXIT[6]   = ESPNOW_MAC_EXIT;
static const uint8_t MAC_CHARGE[6] = ESPNOW_MAC_CHARGE;

ESPNOWManager::ESPNOWManager()
    : _rxQueue(nullptr)
    , _initialised(false)
{
    memcpy(_macExit,   MAC_EXIT,   6);
    memcpy(_macCharge, MAC_CHARGE, 6);
}

ESPNOWManager::~ESPNOWManager() {
    if (_rxQueue) vQueueDelete(_rxQueue);
    if (_instance == this) _instance = nullptr;
}

bool ESPNOWManager::begin() {
    if (_initialised) return true;

    _instance = this;

    _rxQueue = xQueueCreate(16, sizeof(RxMessage));
    if (!_rxQueue) {
        Serial.println("[ESP-NOW] ERROR: Failed to create RX queue");
        return false;
    }

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);

    // Scan for the AP to sync ESP-NOW channel with charge board
    Serial.printf("[ESP-NOW] Scanning for AP '%s' to sync channel...\n", WIFI_SSID);
    int apChannel = -1;
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) {
        if (WiFi.SSID(i) == WIFI_SSID) {
            apChannel = WiFi.channel(i);
            break;
        }
    }
    WiFi.scanDelete();

    if (apChannel > 0) {
        esp_wifi_set_channel(apChannel, WIFI_SECOND_CHAN_NONE);
        Serial.printf("[ESP-NOW] Synced to AP channel %d\n", apChannel);
    } else {
        Serial.println("[ESP-NOW] WARNING: AP not found — using default channel");
    }

    esp_wifi_set_max_tx_power(34);  // ~8.5dBm — plenty for 25cm, saves ~35mA vs default 78
    delay(50);
    Serial.print("[ESP-NOW] WiFi STA MAC: ");
    Serial.println(WiFi.macAddress());

    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW] ERROR: esp_now_init() failed");
        return false;
    }

    esp_now_register_recv_cb(onDataRecv);
    esp_now_register_send_cb(onDataSent);

    bool ok = true;
    ok &= addPeer(_macExit);
    ok &= addPeer(_macCharge);

    if (!ok) {
        Serial.println("[ESP-NOW] WARNING: Some peers could not be added");
    }

    _initialised = true;
    Serial.println("[ESP-NOW] Initialised as ROLE_ENTRANCE");

    Serial.printf("[ESP-NOW] Peer Exit:   %02X:%02X:%02X:%02X:%02X:%02X\n",
                  _macExit[0], _macExit[1], _macExit[2],
                  _macExit[3], _macExit[4], _macExit[5]);
    Serial.printf("[ESP-NOW] Peer Charge: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  _macCharge[0], _macCharge[1], _macCharge[2],
                  _macCharge[3], _macCharge[4], _macCharge[5]);

    return true;
}

bool ESPNOWManager::addPeer(const uint8_t* mac) {
    if (esp_now_is_peer_exist(mac)) return true;

    esp_now_peer_info_t peerInfo = {};
    peerInfo.channel = 0;
    peerInfo.encrypt = false;
    memcpy(peerInfo.peer_addr, mac, 6);

    esp_err_t err = esp_now_add_peer(&peerInfo);
    if (err != ESP_OK) {
        Serial.printf("[ESP-NOW] ERROR: Failed to add peer %02X:%02X:%02X:%02X:%02X:%02X (err=%d)\n",
                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], err);
        return false;
    }
    Serial.printf("[ESP-NOW] Peer added: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    return true;
}

// ─── Static callbacks ────────────────────────────────────────────────────────

void ESPNOWManager::onDataRecv(const uint8_t* mac, const uint8_t* data, int len) {
    if (_instance) _instance->handleReceivedMessage(mac, data, len);
}

void ESPNOWManager::onDataSent(const uint8_t* mac, esp_now_send_status_t status) {
    if (status != ESP_NOW_SEND_SUCCESS) {
        Serial.printf("[ESP-NOW] Send to %02X:%02X:%02X:%02X:%02X:%02X FAILED (status=%d)\n",
                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], status);
    }
}

// ─── Receive handler ─────────────────────────────────────────────────────────

void ESPNOWManager::handleReceivedMessage(const uint8_t* mac, const uint8_t* data, int len) {
    if (len < 1) return;

    RxMessage rx;
    memcpy(rx.senderMac, mac, 6);
    memset(&rx.msg, 0, sizeof(ESPNOWMessage));

    size_t copyLen = (len > (int)sizeof(ESPNOWMessage)) ? sizeof(ESPNOWMessage) : (size_t)len;
    memcpy(&rx.msg, data, copyLen);

    if (xQueueSend(_rxQueue, &rx, 0) != pdTRUE) {
        Serial.println("[ESP-NOW] WARNING: RX queue full, dropping message");
    }
}

// ─── Message processing (called from espnowTask) ─────────────────────────────

int ESPNOWManager::processReceivedMessages() {
    RxMessage rx;
    int count = 0;

    while (xQueueReceive(_rxQueue, &rx, 0) == pdTRUE) {
        count++;
        ESPNOWMsgType type = static_cast<ESPNOWMsgType>(rx.msg.msgType);

        switch (type) {
        case ESPNOWMsgType::MSG_CAR_PASSED: {
            const CarPassedPayload& cp = rx.msg.payload.carPassed;
            Serial.printf("[ESP-NOW] CAR_PASSED dir=%d count=%d from exit\n",
                          cp.direction, cp.newCount);

            // Update shared car count from exit's authoritative count
            if (g_state.take(200)) {
                g_state.carCount = cp.newCount;
                g_state.espnowExitOnline = true;
                g_state.give();
            }
            break;
        }

        case ESPNOWMsgType::MSG_CHARGE_STATE: {
            // Optional: log or display charge state from charge board
            const ChargeStatePayload& cs = rx.msg.payload.chargeState;
            Serial.printf("[ESP-NOW] CHARGE_STATE batt=%d chg=%d %.2fV %.2fA %.1f%%\n",
                          cs.batteryId, cs.isCharging, cs.voltageV, cs.currentA, cs.stateOfChargePct);
            break;
        }

        case ESPNOWMsgType::MSG_STATUS:
            // Entrance doesn't process STATUS (it SENDS status, doesn't receive it)
            Serial.println("[ESP-NOW] Unexpected STATUS received (ignored)");
            break;

        default:
            Serial.printf("[ESP-NOW] Unknown msgType=0x%02X\n", rx.msg.msgType);
            break;
        }
    }
    return count;
}

// ─── Send car-passed to exit ─────────────────────────────────────────────────

bool ESPNOWManager::sendCarPassed(CarDirection dir, int16_t newCount) {
    ESPNOWMessage msg;
    msg.msgType = static_cast<uint8_t>(ESPNOWMsgType::MSG_CAR_PASSED);
    msg.payload.carPassed.direction = static_cast<uint8_t>(dir);
    msg.payload.carPassed.newCount  = newCount;
    msg.payload.carPassed.padding   = 0;

    size_t sendSize = 1 + sizeof(CarPassedPayload);
    esp_err_t err = esp_now_send(_macExit, reinterpret_cast<uint8_t*>(&msg), sendSize);
    if (err != ESP_OK) {
        Serial.printf("[ESP-NOW] sendCarPassed FAILED (err=%d)\n", err);
        return false;
    }
    return true;
}

// ─── Send status to charge ───────────────────────────────────────────────────

bool ESPNOWManager::sendStatus(const StatusPayload& payload) {
    ESPNOWMessage msg;
    msg.msgType = static_cast<uint8_t>(ESPNOWMsgType::MSG_STATUS);
    msg.payload.status = payload;
    statusSetChecksum(msg.payload.status);  // compute checksum

    size_t sendSize = 1 + sizeof(StatusPayload);
    esp_err_t err = esp_now_send(_macCharge, reinterpret_cast<uint8_t*>(&msg), sendSize);
    if (err != ESP_OK) {
        Serial.printf("[ESP-NOW] sendStatus FAILED (err=%d)\n", err);
        return false;
    }
    return true;
}
