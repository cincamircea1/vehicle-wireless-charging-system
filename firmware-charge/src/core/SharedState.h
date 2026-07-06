#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "../config/config.h"
#include "../../include/SensorData.h"

// ============================================================================
//  SharedState — mutex-protected cross-task data for firmware-charge
//
//  Tasks that access this:
//    sensorTask      (writes batteryData)
//    chargeCtrlTask  (reads padStatus, writes chargeState)
//    espnowTask      (writes padStatus from ESP-NOW)
//    displayTask     (reads all)
// ============================================================================

/// Charge control state machine (per battery).
enum class ChargeFsmState : uint8_t {
    CHARGE_IDLE          = 0,   // MOSFET OFF, waiting for car + pad
    CHARGE_WAITING_PAD   = 1,   // Car present, waiting for pad fully down
    CHARGE_ACTIVE        = 2,   // MOSFET ON, charging in progress
    CHARGE_COMPLETE      = 3,   // Battery full, MOSFET OFF, waiting for car to leave
    CHARGE_FAULT         = 4,   // Over-voltage / over-current, MOSFET OFF
};

struct SharedState {
    // ── Thread safety ─────────────────────────────────────────────────────
    SemaphoreHandle_t mutex;

    // ── Battery sensor readings ───────────────────────────────────────────
    SensorData batteryData[2];       // [0]=Batt1, [1]=Batt2

    // ── Charge control ────────────────────────────────────────────────────
    ChargeFsmState chargeState[2];   // [0]=Batt1, [1]=Batt2
    bool mosfetOn[2];                // actual MOSFET state
    bool prevMosfetOn[2];            // previous cycle (for OFF→ON transition detection)

    // ── Coulomb counting ──────────────────────────────────────────────────
    float coulombMah[2];             // accumulated mAh since charge started
    float ocvSocPct[2];              // OCV-based SoC at charge start (baseline)

    // ── Parking status (from entrance/exit via ESP-NOW) ───────────────────
    // [0] = entrance spot (padId=0), [1] = exit spot (padId=1)
    bool     padCarPresent[2];
    uint16_t padPosition[2];
    bool     padFullyDown[2];
    int16_t  carCount;               // net cars in parking

    // ── ESP-NOW peer health ───────────────────────────────────────────────
    bool     espnowEntranceOnline;
    bool     espnowExitOnline;
    uint32_t lastEntranceStatusMs;
    uint32_t lastExitStatusMs;

    // ── Environment (DHT22) ───────────────────────────────────────────────
    float    envTemperature;      // °C
    float    envHumidity;         // % RH

    // ── Convenience helpers ───────────────────────────────────────────────
    bool take(uint32_t timeoutMs = 100) {
        return xSemaphoreTake(mutex, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
    }
    void give() {
        xSemaphoreGive(mutex);
    }
};

/// Global shared state instance — declared in main.cpp.
extern SharedState g_state;
