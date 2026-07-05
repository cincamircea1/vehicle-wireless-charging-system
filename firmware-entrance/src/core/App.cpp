#include "App.h"

// ============================================================================
//  Global instances (declared extern in headers)
// ============================================================================
SharedState   g_state;
ESPNOWManager g_espnow;
App           g_app;

// ============================================================================
//  App::begin — one-time hardware + shared state initialisation
// ============================================================================
void App::begin() {
    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println(F("[Entrance] Booting barrier controller (FreeRTOS)..."));

    // ── Create mutex for shared state ────────────────────────────────────
    g_state.mutex = xSemaphoreCreateMutex();
    if (!g_state.mutex) {
        Serial.println(F("[Entrance] FATAL: Could not create mutex!"));
        return;
    }

    // ── Initialise shared state defaults ──────────────────────────────────
    g_state.barrierDistanceCm = 0.0f;
    g_state.parkDistanceCm    = 0.0f;
    g_state.gateState         = GateFsmState::GATE_IDLE;
    g_state.gateStepCount     = 0;
    g_state.gatePhaseStartMs  = millis();
    g_state.clearStartMs      = 0;
    g_state.gateDeenergized   = false;
    g_state.padPosition       = 0;
    g_state.padFullyDown      = false;
    g_state.carPresent        = false;
    g_state.padDeenergized    = true;
    g_state.carCount          = 0;
    g_state.carCountChanged   = false;
    g_state.espnowExitOnline  = false;
    g_state.espnowChargeOnline = false;
    g_state.lastStatusSentMs  = 0;

    // ── Initialise hardware ──────────────────────────────────────────────
    _stepper.begin();
    _stepper.deenergize();
    _hcsr04.begin();

    _padStepper.begin();
    _padStepper.deenergize();
    _parkSensor.begin();

    g_state.gateDeenergized = true;
    g_state.padDeenergized  = true;

    Serial.println(F("[Entrance] Hardware initialised."));
    Serial.println(F("[Entrance] Gate IDLE — Pad UP — Waiting..."));

    // ── Initialise ESP-NOW ───────────────────────────────────────────────
    if (!g_espnow.begin()) {
        Serial.println(F("[Entrance] WARNING: ESP-NOW init failed — will retry in espnowTask"));
    }
}

// ============================================================================
//  sensorTaskFn — poll ultrasonic sensors every 200ms
// ============================================================================
void App::sensorTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(200);

    Serial.println(F("[sensorTask] Started on Core 0"));

    for (;;) {
        // ── Poll barrier HC-SR04 ──────────────────────────────────────────
        float dist = g_app.hcsr04().measureCm();

        // ── Poll parking HC-SR04 ──────────────────────────────────────────
        float parkDist = g_app.parkSensor().measureCm();

        // ── Update shared state ───────────────────────────────────────────
        if (g_state.take(100)) {
            g_state.barrierDistanceCm = dist;
            g_state.parkDistanceCm    = parkDist;

            // Determine car presence from parking sensor (with hysteresis)
            // Require 3 consecutive consistent readings to change state,
            // preventing oscillation when distance hovers near the threshold.
            static uint8_t parkDebounce = 0;
            const bool parkInRange = (parkDist > 0.0f && parkDist < PARK_TRIGGER_CM);
            const bool prevCarPresent = g_state.carPresent;

            if (prevCarPresent) {
                // Car was present — require N out-of-range readings to clear
                if (!parkInRange) {
                    parkDebounce++;
                    if (parkDebounce >= 3) {
                        g_state.carPresent = false;
                        parkDebounce = 0;
                        Serial.println("[Park] Car LEFT — confirmed after debounce");
                    }
                } else {
                    parkDebounce = 0;  // still in range, reset
                }
            } else {
                // Car was absent — require N in-range readings to confirm
                if (parkInRange) {
                    parkDebounce++;
                    if (parkDebounce >= 3) {
                        g_state.carPresent = true;
                        parkDebounce = 0;
                        Serial.println("[Park] Car DETECTED — confirmed after debounce");
                    }
                } else {
                    parkDebounce = 0;
                }
            }

            // ── Gate trigger detection (in IDLE, with debounce) ────────────
            // Require 3 consecutive readings within trigger range to avoid
            // spurious triggers from sensor noise / reflections.
            static uint8_t gateDebounce = 0;
            const bool inRange = (dist > 0.0f && dist < GATE_TRIGGER_CM);

            if (g_state.gateState == GateFsmState::GATE_IDLE) {
                if (inRange) {
                    gateDebounce++;
                    if (gateDebounce >= 3) {
                        gateDebounce = 0;  // reset for next time

                        // ── Parking capacity check ────────────────────────
                        if (g_state.carCount >= 2) {
                            Serial.printf("[Gate] Vehicle at %.1f cm but parking FULL (count=%d) — gate stays closed.\n",
                                          dist, g_state.carCount);
                        } else {
                            Serial.printf("[Gate] Vehicle at %.1f cm confirmed (debounce) — OPENING!\n", dist);
                            g_state.gateState        = GateFsmState::GATE_OPENING;
                            g_state.gateStepCount    = 0;
                            g_state.gatePhaseStartMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
                            g_state.clearStartMs     = 0;
                            g_state.gateDeenergized  = false;
                        }
                    }
                } else {
                    gateDebounce = 0;  // reset if sensor clears
                }
            } else {
                gateDebounce = 0;  // reset when gate is active
            }

            // ── In OPEN state: track path-clear timer ─────────────────────
            if (g_state.gateState == GateFsmState::GATE_OPEN) {
                bool objectPresent = (dist > 0.0f && dist < GATE_TRIGGER_CM);
                uint32_t nowMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
                if (objectPresent) {
                    g_state.clearStartMs = 0;
                } else if (g_state.clearStartMs == 0) {
                    g_state.clearStartMs = nowMs;
                    Serial.println("[Gate] Path clear — counting down to close...");
                }
            }

            g_state.give();
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

// ============================================================================
//  gateTaskFn — non-blocking gate barrier state machine
// ============================================================================
void App::gateTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t stepPeriod = pdMS_TO_TICKS(STEPPER_STEP_DELAY_MS);

    Serial.println(F("[gateTask] Started on Core 0"));

    for (;;) {
        GateFsmState currentState;
        uint16_t stepCount;
        bool deenergized;
        uint32_t clearStartMs;

        // Read state snapshot
        if (!g_state.take(100)) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        currentState  = g_state.gateState;
        stepCount     = g_state.gateStepCount;
        deenergized   = g_state.gateDeenergized;
        clearStartMs  = g_state.clearStartMs;
        g_state.give();

        switch (currentState) {
        // ──────────────────────────────────────────────────────────────────
        case GateFsmState::GATE_IDLE:
            // Nothing to do — sensorTask handles detection.
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(50));  // low-frequency poll
            break;

        // ──────────────────────────────────────────────────────────────────
        case GateFsmState::GATE_OPENING:
            if (stepCount < GATE_STEPS_90) {
                g_app.stepper().step(Direction::CW);  // raise barrier
                if (g_state.take(100)) {
                    g_state.gateStepCount++;
                    g_state.give();
                }
                xTaskDelayUntil(&lastWakeTime, stepPeriod);
            } else {
                g_app.stepper().deenergize();
                Serial.println("[Gate] OPEN — waiting for car to pass...");
                if (g_state.take(200)) {
                    g_state.gateState        = GateFsmState::GATE_OPEN;
                    g_state.gateDeenergized  = true;
                    g_state.give();
                }
                xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
            }
            break;

        // ──────────────────────────────────────────────────────────────────
        case GateFsmState::GATE_OPEN: {
            uint32_t nowMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
            if (clearStartMs != 0 && (nowMs - clearStartMs) >= GATE_OPEN_MS) {
                Serial.println("[Gate] CLOSING...");
                if (g_state.take(200)) {
                    g_state.gateState        = GateFsmState::GATE_CLOSING;
                    g_state.gateStepCount    = 0;
                    g_state.gateDeenergized  = false;
                    g_state.give();
                }
            }
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(50));
            break;
        }

        // ──────────────────────────────────────────────────────────────────
        case GateFsmState::GATE_CLOSING:
            if (stepCount < GATE_STEPS_90) {
                g_app.stepper().step(Direction::CCW);  // lower barrier
                if (g_state.take(100)) {
                    g_state.gateStepCount++;
                    g_state.give();
                }
                xTaskDelayUntil(&lastWakeTime, stepPeriod);
            } else {
                g_app.stepper().deenergize();
                if (g_state.take(200)) {
                    // Safety: only increment if not already at capacity
                    if (g_state.carCount < 2) {
                        g_state.carCount++;
                        g_state.carCountChanged = true;
                        Serial.printf("[Gate] Car entered — count now: %d\n", g_state.carCount);
                    } else {
                        Serial.printf("[Gate] Gate closed but parking FULL (count=%d) — no increment.\n", g_state.carCount);
                    }
                    g_state.gateState        = GateFsmState::GATE_IDLE;
                    g_state.gateDeenergized  = true;
                    g_state.give();
                }
                xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
            }
            break;
        }
    }
}

// ============================================================================
//  padTaskFn — non-blocking charging pad lift control
// ============================================================================
void App::padTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t stepPeriod = pdMS_TO_TICKS(STEPPER_STEP_DELAY_MS);

    Serial.println(F("[padTask] Started on Core 0"));

    for (;;) {
        bool carPresent;
        uint16_t position;
        bool deenergized;

        if (!g_state.take(100)) {
            vTaskDelay(pdMS_TO_TICKS(5));
            continue;
        }
        carPresent  = g_state.carPresent;
        position    = g_state.padPosition;
        deenergized = g_state.padDeenergized;
        g_state.give();

        // ── Car present → lower pad ───────────────────────────────────────
        if (carPresent && position < PAD_STEPS_TRAVEL) {
            g_app.padStepper().step(Direction::CCW);  // lower
            if (g_state.take(100)) {
                g_state.padPosition++;
                g_state.padDeenergized = false;
                // Check if fully down
                if (g_state.padPosition >= PAD_STEPS_TRAVEL) {
                    g_state.padFullyDown = true;
                    Serial.printf("[Pad] FULLY DOWN at position %u\n", g_state.padPosition);
                }
                g_state.give();
            }
            xTaskDelayUntil(&lastWakeTime, stepPeriod);
        }
        // ── No car → raise pad ────────────────────────────────────────────
        else if (!carPresent && position > 0) {
            g_app.padStepper().step(Direction::CW);  // raise
            if (g_state.take(100)) {
                g_state.padPosition--;
                g_state.padDeenergized = false;
                g_state.padFullyDown   = false;
                g_state.give();
            }
            xTaskDelayUntil(&lastWakeTime, stepPeriod);
        }
        // ── Idle at endpoint → deenergize ─────────────────────────────────
        else if (!deenergized) {
            g_app.padStepper().deenergize();
            if (g_state.take(100)) {
                g_state.padDeenergized = true;
                g_state.give();
            }
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
        } else {
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(50));
        }
    }
}

// ============================================================================
//  espnowTaskFn — ESP-NOW communication handler
// ============================================================================
void App::espnowTaskFn(void* pvParams) {
    Serial.println(F("[espnowTask] Started on Core 1"));

    // Retry init if failed in begin()
    while (!g_espnow.begin()) {
        Serial.println(F("[espnowTask] ESP-NOW init retry in 2s..."));
        vTaskDelay(pdMS_TO_TICKS(2000));
    }

    TickType_t lastStatusWakeTime = xTaskGetTickCount();
    const TickType_t statusPeriod = pdMS_TO_TICKS(500);  // send status every 500ms

    for (;;) {
        // ── Process received messages ─────────────────────────────────────
        int processed = g_espnow.processReceivedMessages();
        if (processed > 0) {
            // Messages were processed; yield to let other tasks run
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        // ── Check if car count changed (car just passed gate) ─────────────
        bool sendCarPassed = false;
        int16_t currentCount = 0;
        if (g_state.take(100)) {
            sendCarPassed = g_state.carCountChanged;
            currentCount  = g_state.carCount;
            if (sendCarPassed) {
                g_state.carCountChanged = false;
            }
            g_state.give();
        }

        if (sendCarPassed) {
            g_espnow.sendCarPassed(CarDirection::DIR_IN, currentCount);
        }

        // ── Periodic status report to charge ──────────────────────────────
        if (xTaskGetTickCount() - lastStatusWakeTime >= statusPeriod) {
            lastStatusWakeTime = xTaskGetTickCount();

            StatusPayload status;
            if (g_state.take(100)) {
                status.padId        = 0;  // entrance = padId 0
                status.carPresent   = g_state.carPresent ? 1 : 0;
                status.padPosition  = g_state.padPosition;
                status.padFullyDown = g_state.padFullyDown ? 1 : 0;
                status.carCount     = g_state.carCount;
                g_state.lastStatusSentMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
                g_state.give();
            }

            g_espnow.sendStatus(status);
        }

        // Yield if nothing to do
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
