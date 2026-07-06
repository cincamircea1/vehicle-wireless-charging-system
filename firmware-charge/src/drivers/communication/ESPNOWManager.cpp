#include "ESPNOWManager.h"
#include "../../core/SharedState.h"
#include <esp_wifi.h>

// ============================================================================
//  ESPNOWManager — firmware-charge implementation
// ============================================================================

ESPNOWManager* ESPNOWManager::_instance = nullptr;

// ─── MAC address arrays (from secrets.h) ────────────────────────────────────
static const uint8_t MAC_ENTRANCE[6] = ESPNOW_MAC_ENTRANCE;
static const uint8_t MAC_EXIT[6]     = ESPNOW_MAC_EXIT;

ESPNOWManager::ESPNOWManager()
    : _rxQueue(nullptr)
    , _initialised(false)
{
    memcpy(_macEntrance, MAC_ENTRANCE, 6);
    memcpy(_macExit,     MAC_EXIT,     6);
}

ESPNOWManager::~ESPNOWManager() {
    if (_rxQueue) vQueueDelete(_rxQueue);
    if (_instance == this) _instance = nullptr;
}

bool ESPNOWManager::begin() {
    if (_initialised) return true;

    _instance = this;

    // ── Create receive queue ─────────────────────────────────────────────
    _rxQueue = xQueueCreate(16, sizeof(RxMessage));
    if (!_rxQueue) {
        Serial.println("[ESP-NOW] ERROR: Failed to create RX queue");
        return false;
    }

    // ── Init WiFi in Station mode ────────────────────────────────────────
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    delay(100);

    // Scan for the AP to lock ESP-NOW to the same channel before MQTT WiFi connects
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

    // ── Init ESP-NOW ─────────────────────────────────────────────────────
    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESP-NOW] ERROR: esp_now_init() failed");
        return false;
    }

    esp_now_register_recv_cb(onDataRecv);
    esp_now_register_send_cb(onDataSent);

    // ── Add peers ────────────────────────────────────────────────────────
    bool ok = true;
    ok &= addPeer(_macEntrance);
    ok &= addPeer(_macExit);

    if (!ok) {
        Serial.println("[ESP-NOW] WARNING: Some peers could not be added");
    }

    _initialised = true;
    Serial.println("[ESP-NOW] Initialised as ROLE_CHARGE");

    // Print peer info
    Serial.printf("[ESP-NOW] Peer Entrance: %02X:%02X:%02X:%02X:%02X:%02X\n",
                  _macEntrance[0], _macEntrance[1], _macEntrance[2],
                  _macEntrance[3], _macEntrance[4], _macEntrance[5]);
    Serial.printf("[ESP-NOW] Peer Exit:     %02X:%02X:%02X:%02X:%02X:%02X\n",
                  _macExit[0], _macExit[1], _macExit[2],
                  _macExit[3], _macExit[4], _macExit[5]);

    return true;
}

bool ESPNOWManager::addPeer(const uint8_t* mac) {
    // Check if peer is already added
    if (esp_now_is_peer_exist(mac)) return true;

    esp_now_peer_info_t peerInfo = {};
    peerInfo.channel = 0;  // current channel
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

// ─── Static ESP-NOW callbacks ────────────────────────────────────────────────

void ESPNOWManager::onDataRecv(const uint8_t* mac, const uint8_t* data, int len) {
    if (_instance) {
        _instance->handleReceivedMessage(mac, data, len);
    }
}

void ESPNOWManager::onDataSent(const uint8_t* mac, esp_now_send_status_t status) {
    // Optional: log failures
    if (status != ESP_NOW_SEND_SUCCESS) {
        Serial.printf("[ESP-NOW] Send to %02X:%02X:%02X:%02X:%02X:%02X FAILED (status=%d)\n",
                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5], status);
    }
}

// ─── Receive handler (queues message for espnowTask) ─────────────────────────

void ESPNOWManager::handleReceivedMessage(const uint8_t* mac, const uint8_t* data, int len) {
    if (len < 1) return;  // need at least msgType byte

    RxMessage rx;
    memcpy(rx.senderMac, mac, 6);
    memset(&rx.msg, 0, sizeof(ESPNOWMessage));

    size_t copyLen = (len > (int)sizeof(ESPNOWMessage)) ? sizeof(ESPNOWMessage) : (size_t)len;
    memcpy(&rx.msg, data, copyLen);

    // Queue for espnowTask processing (non-blocking send from callback)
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
        case ESPNOWMsgType::MSG_STATUS: {
            const StatusPayload& s = rx.msg.payload.status;
            if (!statusChecksumValid(s)) {
                Serial.printf("[ESP-NOW] STATUS padId=%d: CHECKSUM FAILED — discarded\n", s.padId);
                break;
            }

            // Update shared state (log only on meaningful changes)
            if (g_state.take(200)) {
                uint8_t idx = (s.padId == 0) ? 0 : 1;
                bool carChanged   = (g_state.padCarPresent[idx] != (bool)s.carPresent);
                bool downChanged  = (g_state.padFullyDown[idx]  != (bool)s.padFullyDown);
                bool countChanged = (g_state.carCount != s.carCount);

                g_state.padCarPresent[idx] = s.carPresent;
                g_state.padPosition[idx]   = s.padPosition;
                g_state.padFullyDown[idx]  = s.padFullyDown;
                g_state.carCount           = s.carCount;

                if (s.padId == 0) {
                    g_state.lastEntranceStatusMs = millis();
                    g_state.espnowEntranceOnline = true;
                } else {
                    g_state.lastExitStatusMs = millis();
                    g_state.espnowExitOnline = true;
                }

                // Only log when something actually changed
                if (carChanged)  Serial.printf("[ESP-NOW] Pad%d: car %s\n", s.padId, s.carPresent ? "PRESENT" : "gone");
                if (downChanged) Serial.printf("[ESP-NOW] Pad%d: pad %s\n", s.padId, s.padFullyDown ? "FULLY DOWN" : "not down");
                if (countChanged) Serial.printf("[ESP-NOW] Car count now: %d\n", s.carCount);

                // Heartbeat: if nothing changed for 30s, log an alive message
                static uint32_t lastHeartbeat[2] = {0, 0};
                uint32_t now = millis();
                if (!carChanged && !downChanged && !countChanged) {
                    if (now - lastHeartbeat[idx] > 30000) {
                        Serial.printf("[ESP-NOW] Pad%d alive (car=%d down=%d count=%d)\n",
                                      s.padId, s.carPresent, s.padFullyDown, s.carCount);
                        lastHeartbeat[idx] = now;
                    }
                } else {
                    lastHeartbeat[idx] = now;
                }

                g_state.give();
            }
            break;
        }

        case ESPNOWMsgType::MSG_CAR_PASSED:
            // Charge doesn't act on CAR_PASSED — silently ignore
            break;

        default:
            Serial.printf("[ESP-NOW] Unknown msgType=0x%02X from %02X:%02X:%02X:%02X:%02X:%02X\n",
                          rx.msg.msgType,
                          rx.senderMac[0], rx.senderMac[1], rx.senderMac[2],
                          rx.senderMac[3], rx.senderMac[4], rx.senderMac[5]);
            break;
        }
    }
    return count;
}

// ─── Send charge state to a peer ─────────────────────────────────────────────

bool ESPNOWManager::sendChargeState(uint8_t peerMac[6], const ChargeStatePayload& payload) {
    ESPNOWMessage msg;
    msg.msgType = static_cast<uint8_t>(ESPNOWMsgType::MSG_CHARGE_STATE);
    msg.payload.chargeState = payload;

    size_t sendSize = 1 + sizeof(ChargeStatePayload);  // msgType + payload
    esp_err_t err = esp_now_send(peerMac, reinterpret_cast<uint8_t*>(&msg), sendSize);
    if (err != ESP_OK) {
        Serial.printf("[ESP-NOW] sendChargeState FAILED (err=%d)\n", err);
        return false;
    }
    return true;
}

// ─── Peer status check ───────────────────────────────────────────────────────

bool ESPNOWManager::isPeerOnline(uint8_t peerMac[6]) {
    // ESP-NOW doesn't have a direct "is peer online" API.
    // We rely on the shared state timestamps instead.
    return true;  // delegate to caller to check g_state.lastXxxStatusMs
}
