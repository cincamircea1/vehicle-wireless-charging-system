#include "App.h"
#include <ArduinoJson.h>

// ============================================================================
//  Global instances (declared extern in headers)
// ============================================================================
SharedState      g_state;
WifiMqttManager  g_wifiMqtt;
App              g_app;

// ============================================================================
//  App::begin — one-time hardware + shared state initialisation
// ============================================================================
void App::begin() {
    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println(F("[Exit] Booting exit barrier controller (FreeRTOS)..."));

    // ── Create mutex for shared state ────────────────────────────────────
    g_state.mutex = xSemaphoreCreateMutex();
    if (!g_state.mutex) {
        Serial.println(F("[Exit] FATAL: Could not create mutex!"));
        return;
    }

    // ── Initialise shared state defaults ──────────────────────────────────
    g_state.barrierDistanceCm  = 0.0f;
    g_state.parkDistanceCm     = 0.0f;
    g_state.gateState          = GateFsmState::GATE_IDLE;
    g_state.gateStepCount      = 0;
    g_state.gatePhaseStartMs   = millis();
    g_state.clearStartMs       = 0;
    g_state.gateDeenergized    = false;
    g_state.padPosition        = 0;
    g_state.padFullyDown       = false;
    g_state.carPresent         = false;
    g_state.padDeenergized     = true;
    g_state.carCount           = 0;
    g_state.carCountChanged    = false;
    g_state.espnowEntranceOnline = false;
    g_state.espnowChargeOnline  = false;
    g_state.lastStatusSentMs   = 0;

    // ── Initialise hardware ──────────────────────────────────────────────
    _stepper.begin();
    _stepper.deenergize();
    _hcsr04.begin();

    _padStepper.begin();
    _padStepper.deenergize();
    _parkSensor.begin();

    g_state.gateDeenergized = true;
    g_state.padDeenergized  = true;

    Serial.println(F("[Exit] Hardware initialised."));
    Serial.println(F("[Exit] Gate IDLE — Pad UP — Waiting..."));

    // ── MQTT init handled by mqttTaskFn (Core 1) ──────────────────────
    Serial.println(F("[Exit] MQTT will connect in mqttTask..."));
}

// ============================================================================
//  sensorTaskFn — poll ultrasonic sensors every 200ms
// ============================================================================
void App::sensorTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(200);

    Serial.println(F("[sensorTask] Started on Core 0"));

    for (;;) {
        float dist     = g_app.hcsr04().measureCm();
        float parkDist = g_app.parkSensor().measureCm();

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
                if (!parkInRange) {
                    parkDebounce++;
                    if (parkDebounce >= 3) {
                        g_state.carPresent = false;
                        parkDebounce = 0;
                        Serial.println("[Park#2] Car LEFT — confirmed after debounce");
                    }
                } else {
                    parkDebounce = 0;
                }
            } else {
                if (parkInRange) {
                    parkDebounce++;
                    if (parkDebounce >= 3) {
                        g_state.carPresent = true;
                        parkDebounce = 0;
                        Serial.println("[Park#2] Car DETECTED — confirmed after debounce");
                    }
                } else {
                    parkDebounce = 0;
                }
            }

            // Gate trigger detection (in IDLE, with debounce)
            static uint8_t gateDebounce = 0;
            const bool inRange = (dist > 0.0f && dist < GATE_TRIGGER_CM);

            if (g_state.gateState == GateFsmState::GATE_IDLE) {
                if (inRange) {
                    gateDebounce++;
                    if (gateDebounce >= 3) {
                        gateDebounce = 0;
                        Serial.printf("[Exit-Gate] Vehicle at %.1f cm confirmed — OPENING!\n", dist);
                        g_state.gateState        = GateFsmState::GATE_OPENING;
                        g_state.gateStepCount    = 0;
                        g_state.gatePhaseStartMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
                        g_state.clearStartMs     = 0;
                        g_state.gateDeenergized  = false;
                    }
                } else {
                    gateDebounce = 0;
                }
            } else {
                gateDebounce = 0;
            }

            // In OPEN state: track path-clear timer
            if (g_state.gateState == GateFsmState::GATE_OPEN) {
                bool objectPresent = (dist > 0.0f && dist < GATE_TRIGGER_CM);
                uint32_t nowMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
                if (objectPresent) {
                    g_state.clearStartMs = 0;
                } else if (g_state.clearStartMs == 0) {
                    g_state.clearStartMs = nowMs;
                    Serial.println("[Exit-Gate] Path clear — counting down to close...");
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
        uint32_t clearStartMs;

        if (!g_state.take(100)) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
        currentState = g_state.gateState;
        stepCount    = g_state.gateStepCount;
        clearStartMs = g_state.clearStartMs;
        g_state.give();

        switch (currentState) {
        case GateFsmState::GATE_IDLE:
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(50));
            break;

        case GateFsmState::GATE_OPENING:
            if (stepCount < GATE_STEPS_90) {
                g_app.stepper().step(Direction::CW);
                if (g_state.take(100)) { g_state.gateStepCount++; g_state.give(); }
                xTaskDelayUntil(&lastWakeTime, stepPeriod);
            } else {
                g_app.stepper().deenergize();
                Serial.println("[Exit-Gate] OPEN — waiting for car to pass...");
                if (g_state.take(200)) {
                    g_state.gateState       = GateFsmState::GATE_OPEN;
                    g_state.gateDeenergized = true;
                    g_state.give();
                }
                xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
            }
            break;

        case GateFsmState::GATE_OPEN: {
            uint32_t nowMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
            if (clearStartMs != 0 && (nowMs - clearStartMs) >= GATE_OPEN_MS) {
                Serial.println("[Exit-Gate] CLOSING...");
                if (g_state.take(200)) {
                    g_state.gateState       = GateFsmState::GATE_CLOSING;
                    g_state.gateStepCount   = 0;
                    g_state.gateDeenergized = false;
                    g_state.give();
                }
            }
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(50));
            break;
        }

        case GateFsmState::GATE_CLOSING:
            if (stepCount < GATE_STEPS_90) {
                g_app.stepper().step(Direction::CCW);
                if (g_state.take(100)) { g_state.gateStepCount++; g_state.give(); }
                xTaskDelayUntil(&lastWakeTime, stepPeriod);
            } else {
                g_app.stepper().deenergize();
                if (g_state.take(200)) {
                    // Safety: don't go below zero — gate shouldn't open if parking is empty
                    if (g_state.carCount > 0) {
                        g_state.carCount--;
                        g_state.carCountChanged = true;
                        Serial.printf("[Exit-Gate] Car exited — count now: %d\n", g_state.carCount);
                    } else {
                        Serial.printf("[Exit-Gate] Gate closed but count already 0 — no decrement.\n");
                    }
                    g_state.gateState       = GateFsmState::GATE_IDLE;
                    g_state.gateDeenergized = true;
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

        if (!g_state.take(100)) { vTaskDelay(pdMS_TO_TICKS(5)); continue; }
        carPresent  = g_state.carPresent;
        position    = g_state.padPosition;
        deenergized = g_state.padDeenergized;
        g_state.give();

        if (carPresent && position < PAD_STEPS_TRAVEL) {
            g_app.padStepper().step(Direction::CCW);
            if (g_state.take(100)) {
                g_state.padPosition++;
                g_state.padDeenergized = false;
                if (g_state.padPosition >= PAD_STEPS_TRAVEL) {
                    g_state.padFullyDown = true;
                    Serial.printf("[Pad#2] FULLY DOWN at position %u\n", g_state.padPosition);
                }
                g_state.give();
            }
            xTaskDelayUntil(&lastWakeTime, stepPeriod);
        } else if (!carPresent && position > 0) {
            g_app.padStepper().step(Direction::CW);
            if (g_state.take(100)) {
                g_state.padPosition--;
                g_state.padDeenergized = false;
                g_state.padFullyDown   = false;
                g_state.give();
            }
            xTaskDelayUntil(&lastWakeTime, stepPeriod);
        } else if (!deenergized) {
            g_app.padStepper().deenergize();
            if (g_state.take(100)) { g_state.padDeenergized = true; g_state.give(); }
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(100));
        } else {
            xTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(50));
        }
    }
}

// ============================================================================
// ============================================================================
//  mqttTaskFn — MQTT spot status publish + car count sync (replaces ESP-NOW)
// ============================================================================

static void onCarCountMqtt(const char* topic, const char* payload) {
    int16_t count = atoi(payload);
    if (g_state.take(100)) {
        g_state.carCount = count;
        Serial.printf("[MQTT] Car count sync: %d\n", count);
        g_state.give();
    }
}

void App::mqttTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(5000);

    Serial.println(F("[mqttTask] Started on Core 1"));

    g_wifiMqtt.begin();
    g_wifiMqtt.subscribe(MQTT_TOPIC_CAR_COUNT, onCarCountMqtt);
    Serial.println(F("[mqttTask] WiFi+MQTT ready"));

    for (;;) {
        if (g_wifiMqtt.ensureConnected()) {
            // ── Publish car count if changed (gate just closed) ─────────
            bool sendCount = false;
            int16_t currentCount = 0;
            if (g_state.take(100)) {
                sendCount = g_state.carCountChanged;
                currentCount = g_state.carCount;
                if (sendCount) g_state.carCountChanged = false;
                g_state.give();
            }
            if (sendCount) {
                g_wifiMqtt.publishCarCount(currentCount);
                Serial.printf("[MQTT] Published car count: %d\n", currentCount);
            }

            // ── Build & publish spot status JSON ────────────────────────
            JsonDocument doc;
            if (g_state.take(100)) {
                doc["padId"]        = 1;
                doc["occupied"]     = g_state.carPresent;
                doc["actuator"]     = g_state.padFullyDown ? "lowered" : "raised";
                doc["padPosition"]  = g_state.padPosition;
                doc["padFullyDown"] = g_state.padFullyDown;
                doc["carCount"]     = g_state.carCount;
                g_state.give();
            }
            char buf[256];
            serializeJson(doc, buf, sizeof(buf));
            g_wifiMqtt.publishStatus(buf);
        }
        vTaskDelayUntil(&lastWakeTime, period);
    }
}
