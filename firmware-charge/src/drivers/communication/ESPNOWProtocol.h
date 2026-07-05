#pragma once

#include <cstdint>

// ============================================================================
//  ESP-NOW Communication Protocol — Vehicle Wireless Charging System
//
//  Topology:
//    Entrance ↔ Exit   : MSG_CAR_PASSED  (share car count)
//    Entrance → Charge  : MSG_STATUS      (parking pad #1 status)
//    Exit     → Charge  : MSG_STATUS      (parking pad #2 status)
//    Charge   → Entrance/Exit : MSG_CHARGE_STATE (optional, for future display)
//
//  This file is IDENTICAL across all 3 firmwares.
// ============================================================================

// ─── Message Type Identifiers ────────────────────────────────────────────────

enum class ESPNOWMsgType : uint8_t {
    MSG_CAR_PASSED   = 0x01,   // Entrance↔Exit: car entered or exited
    MSG_STATUS       = 0x02,   // Entrance/Exit → Charge: parking spot status
    MSG_CHARGE_STATE = 0x03,   // Charge → Entrance/Exit: charging information
};

// ─── Car Direction (for MSG_CAR_PASSED) ──────────────────────────────────────

enum class CarDirection : uint8_t {
    DIR_IN  = 1,    // Car entered through entrance gate
    DIR_OUT = 0,    // Car exited through exit gate
};

// ─── Device Roles ────────────────────────────────────────────────────────────

enum class ESPNOWRole : uint8_t {
    ROLE_CHARGE    = 0,
    ROLE_ENTRANCE  = 1,
    ROLE_EXIT      = 2,
};

// ─── Message Payloads (packed for ESP-NOW wire transfer) ─────────────────────

/// Entrance ↔ Exit: sent when a car passes through either gate.
struct __attribute__((packed)) CarPassedPayload {
    uint8_t  direction;     // CarDirection: 1=IN, 0=OUT
    int16_t  newCount;      // Updated total car count in parking
    uint8_t  padding;       // alignment
};

/// Entrance/Exit → Charge: periodic status of one parking spot.
struct __attribute__((packed)) StatusPayload {
    uint8_t  padId;         // 0 = entrance spot, 1 = exit spot
    uint8_t  carPresent;    // bool: 1 = car detected in spot
    uint16_t padPosition;   // Current step count (0 → PAD_STEPS_TRAVEL)
    uint8_t  padFullyDown;  // bool: padPosition == PAD_STEPS_TRAVEL
    int16_t  carCount;      // Current net car count in parking
    uint8_t  checksum;      // Simple XOR of bytes 0..8 (excluding this field)
};

/// Charge → Entrance/Exit: current charging status (optional).
struct __attribute__((packed)) ChargeStatePayload {
    uint8_t  batteryId;         // 0 or 1
    uint8_t  isCharging;        // bool: MOSFET is ON
    float    voltageV;
    float    currentA;
    float    stateOfChargePct;  // 0.0–100.0
};

// ─── Unified Message Structure ───────────────────────────────────────────────

#define ESPNOW_PAYLOAD_MAX  250   // ESP-NOW absolute max payload

struct __attribute__((packed)) ESPNOWMessage {
    uint8_t  msgType;         // ESPNOWMsgType cast to uint8_t
    union {
        CarPassedPayload   carPassed;
        StatusPayload      status;
        ChargeStatePayload chargeState;
        uint8_t            raw[ESPNOW_PAYLOAD_MAX - 1];  // −1 for msgType byte
    } payload;
};

// ─── Helpers ─────────────────────────────────────────────────────────────────

/// Compute simple XOR checksum over first `len` bytes of `data`.
inline uint8_t espnowChecksum(const uint8_t* data, size_t len) {
    uint8_t cs = 0;
    for (size_t i = 0; i < len; ++i) cs ^= data[i];
    return cs;
}

/// Verify a StatusPayload checksum.
inline bool statusChecksumValid(const StatusPayload& p) {
    const uint8_t* raw = reinterpret_cast<const uint8_t*>(&p);
    // Checksum covers bytes 0..(sizeof(StatusPayload)-2), i.e. exclude the checksum byte itself
    return espnowChecksum(raw, sizeof(StatusPayload) - 1) == p.checksum;
}

/// Compute and set checksum on a StatusPayload.
inline void statusSetChecksum(StatusPayload& p) {
    const uint8_t* raw = reinterpret_cast<const uint8_t*>(&p);
    p.checksum = espnowChecksum(raw, sizeof(StatusPayload) - 1);
}

// ─── Peer MAC Addresses (filled from secrets.h at runtime) ───────────────────
// Each firmware only stores MACs of the peers it communicates with.
// These are extern'd here so ESPNOWManager can reference them.
// Actual values are #define'd in each firmware's config/secrets.h.

// Example format (in secrets.h):
//   #define ESPNOW_MAC_CHARGE    {0xA0, 0xA3, 0xB3, 0x90, 0xC2, 0x0C}
//   #define ESPNOW_MAC_ENTRANCE  {0x00, 0x70, 0x07, 0xA3, 0xAA, 0x20}
//   #define ESPNOW_MAC_EXIT      {0x30, 0xC6, 0xF7, 0x43, 0x1A, 0xD4}
