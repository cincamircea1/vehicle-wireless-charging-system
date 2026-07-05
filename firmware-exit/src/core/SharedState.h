#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "../config/config.h"

// ============================================================================
//  SharedState — mutex-protected cross-task data for firmware-exit
//
//  Tasks that access this:
//    sensorTask    (writes distances)
//    gateTask      (reads sensor, writes gateState/stepCount/carCount)
//    padTask       (reads sensor, writes padPosition/padFullyDown)
//    espnowTask    (reads/writes carCount, reads pad status for reporting)
// ============================================================================

/// Gate state machine (mirrors App.h GateState for cross-task access).
enum class GateFsmState : uint8_t {
    GATE_IDLE    = 0,
    GATE_OPENING = 1,
    GATE_OPEN    = 2,
    GATE_CLOSING = 3,
};

struct SharedState {
    // ── Thread safety ─────────────────────────────────────────────────────
    SemaphoreHandle_t mutex;

    // ── Sensor readings ───────────────────────────────────────────────────
    float barrierDistanceCm;         // HC-SR04 #1 (barrier)
    float parkDistanceCm;            // HC-SR04 #2 (parking spot)

    // ── Gate state ────────────────────────────────────────────────────────
    GateFsmState gateState;
    uint16_t     gateStepCount;
    uint32_t     gatePhaseStartMs;
    uint32_t     clearStartMs;
    bool         gateDeenergized;

    // ── Pad state ─────────────────────────────────────────────────────────
    uint16_t padPosition;            // 0 = up, PAD_STEPS_TRAVEL = fully down
    bool     padFullyDown;
    bool     carPresent;             // car detected in parking spot
    bool     padDeenergized;

    // ── Car count (synced with entrance via ESP-NOW) ──────────────────────
    int16_t  carCount;
    bool     carCountChanged;        // flag: gateTask signals espnowTask

    // ── ESP-NOW peer health ───────────────────────────────────────────────
    bool     espnowEntranceOnline;
    bool     espnowChargeOnline;
    uint32_t lastStatusSentMs;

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
