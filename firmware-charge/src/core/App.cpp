#include "App.h"

// ============================================================================
//  Global instances
// ============================================================================
SharedState   g_state;
ESPNOWManager g_espnow;
App           g_app;

// ── Charge control constants ────────────────────────────────────────────────
#define CHARGE_FULL_VOLTAGE     4.18f   // V — terminate charging
#define CHARGE_TERM_CURRENT     0.05f   // A — C/50 termination current
#define CHARGE_OVER_VOLTAGE     4.25f   // V — fault threshold
#define CHARGE_OVER_CURRENT     3.00f   // A — fault threshold
#define ESPNOW_WATCHDOG_MS      10000   // ms — peer comm timeout

// ============================================================================
//  App::begin — one-time hardware + shared state init
// ============================================================================
void App::begin() {
    Serial.begin(115200);
    delay(500);
    Serial.println();
    Serial.println(F("╔══════════════════════════════════════════════════════╗"));
    Serial.println(F("║   DUAL BATTERY CHARGING CONTROLLER — firmware-charge ║"));
    Serial.println(F("║   ESP32 NodeMCU-32S  |  FreeRTOS  |  ESP-NOW        ║"));
    Serial.println(F("╚══════════════════════════════════════════════════════╝"));
    Serial.println();

    // ── Create mutex ─────────────────────────────────────────────────────
    g_state.mutex = xSemaphoreCreateMutex();
    if (!g_state.mutex) {
        Serial.println(F("[Charge] FATAL: Could not create mutex!"));
        return;
    }

    // ── Init shared state defaults ────────────────────────────────────────
    memset(&g_state.batteryData, 0, sizeof(g_state.batteryData));
    g_state.batteryData[0].label = "Batt1";
    g_state.batteryData[1].label = "Batt2";
    for (int i = 0; i < 2; i++) {
        g_state.chargeState[i] = ChargeFsmState::CHARGE_IDLE;
        g_state.mosfetOn[i]    = false;
        g_state.padCarPresent[i] = false;
        g_state.padPosition[i]   = 0;
        g_state.padFullyDown[i]  = false;
    }
    g_state.carCount             = 0;
    g_state.espnowEntranceOnline = false;
    g_state.espnowExitOnline     = false;
    g_state.lastEntranceStatusMs = 0;
    g_state.lastExitStatusMs     = 0;

    // ── Init hardware ────────────────────────────────────────────────────
    // MOSFETs start OFF (safety — only turn on when pad is down)
    _mosfet1.begin();
    _mosfet2.begin();
    _mosfet1.turnOff();
    _mosfet2.turnOff();
    _voltageSensor1.begin();
    _currentSensor1.begin();
    _voltageSensor2.begin();
    _currentSensor2.begin();

    Serial.println(F("[Charge] MOSFETs OFF — waiting for ESP-NOW pad status."));
    Serial.println();

    // ── Init ESP-NOW (receive only; no send needed from charge initially) ─
    if (!g_espnow.begin()) {
        Serial.println(F("[Charge] WARNING: ESP-NOW init failed — will retry in espnowTask"));
    }
}

// ============================================================================
//  sensorTaskFn — read voltage/current sensors every READ_INTERVAL_MS
// ============================================================================
void App::sensorTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(READ_INTERVAL_MS);

    Serial.println(F("[sensorTask] Started on Core 0"));

    for (;;) {
        // ── Read Battery 1 ────────────────────────────────────────────────
        float v1 = g_app.voltageSensor1().readVoltage(ADC_SAMPLES);
        float i1 = g_app.currentSensor1().readCurrent(ADC_SAMPLES);

        // ── Read Battery 2 ────────────────────────────────────────────────
        float v2 = g_app.voltageSensor2().readVoltage(ADC_SAMPLES);
        float i2 = g_app.currentSensor2().readCurrent(ADC_SAMPLES);

        // ── Update shared state ───────────────────────────────────────────
        if (g_state.take(200)) {
            g_state.batteryData[0].batteryVoltageV  = v1;
            g_state.batteryData[0].chargeCurrentA   = i1;
            g_state.batteryData[0].chargePowerW     = v1 * i1;
            g_state.batteryData[0].stateOfChargePct = App::estimateSoC(v1);

            g_state.batteryData[1].batteryVoltageV  = v2;
            g_state.batteryData[1].chargeCurrentA   = i2;
            g_state.batteryData[1].chargePowerW     = v2 * i2;
            g_state.batteryData[1].stateOfChargePct = App::estimateSoC(v2);

            g_state.give();
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

// ============================================================================
//  chargeCtrlTaskFn — per-battery charge FSM + MOSFET control
// ============================================================================
void App::chargeCtrlTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(500);

    Serial.println(F("[chargeCtrl] Started on Core 0"));

    // Local FSM state per battery (so we can log transitions)
    ChargeFsmState localState[2] = { ChargeFsmState::CHARGE_IDLE, ChargeFsmState::CHARGE_IDLE };

    for (;;) {
        // ── Process each battery independently ────────────────────────────
        for (int batt = 0; batt < 2; batt++) {
            uint8_t padIdx = batt;  // batt0→padIdx0 (entrance spot), batt1→padIdx1 (exit spot)

            // Read snapshot
            float voltage, current;
            bool carPresent, padDown;
            ChargeFsmState currentFsm;
            uint32_t lastStatusMs;

            if (!g_state.take(200)) break;

            voltage     = g_state.batteryData[batt].batteryVoltageV;
            current     = g_state.batteryData[batt].chargeCurrentA;
            carPresent  = g_state.padCarPresent[padIdx];
            padDown     = g_state.padFullyDown[padIdx];
            currentFsm  = g_state.chargeState[batt];

            // ESP-NOW watchdog check
            if (padIdx == 0)
                lastStatusMs = g_state.lastEntranceStatusMs;
            else
                lastStatusMs = g_state.lastExitStatusMs;

            uint32_t nowMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
            bool commLost = (lastStatusMs > 0) && (nowMs - lastStatusMs > ESPNOW_WATCHDOG_MS);

            // ── FSM transitions ───────────────────────────────────────────
            ChargeFsmState nextState = currentFsm;

            switch (currentFsm) {
            case ChargeFsmState::CHARGE_IDLE:
                if (carPresent) {
                    nextState = ChargeFsmState::CHARGE_WAITING_PAD;
                }
                break;

            case ChargeFsmState::CHARGE_WAITING_PAD:
                if (!carPresent) {
                    nextState = ChargeFsmState::CHARGE_IDLE;  // car left
                } else if (padDown) {
                    nextState = ChargeFsmState::CHARGE_ACTIVE;
                }
                break;

            case ChargeFsmState::CHARGE_ACTIVE:
                // Fault checks first
                if (voltage > CHARGE_OVER_VOLTAGE || current > CHARGE_OVER_CURRENT) {
                    nextState = ChargeFsmState::CHARGE_FAULT;
                }
                // Charge complete? (CC/CV termination)
                else if (voltage >= CHARGE_FULL_VOLTAGE && current < CHARGE_TERM_CURRENT) {
                    nextState = ChargeFsmState::CHARGE_COMPLETE;
                }
                // Car left or comm lost?
                else if (!carPresent || commLost) {
                    nextState = ChargeFsmState::CHARGE_IDLE;
                }
                break;

            case ChargeFsmState::CHARGE_COMPLETE:
                if (!carPresent) {
                    nextState = ChargeFsmState::CHARGE_IDLE;  // car left, reset
                }
                // Stay COMPLETE as long as car is present
                break;

            case ChargeFsmState::CHARGE_FAULT:
                // Stay in FAULT until car leaves
                if (!carPresent) {
                    nextState = ChargeFsmState::CHARGE_IDLE;
                }
                break;
            }

            // ── Additional safety: comm lost forces IDLE ──────────────────
            if (commLost && nextState != ChargeFsmState::CHARGE_IDLE
                && nextState != ChargeFsmState::CHARGE_FAULT) {
                nextState = ChargeFsmState::CHARGE_IDLE;
            }

            // ── State transition logging ──────────────────────────────────
            if (nextState != currentFsm) {
                const char* stateNames[] = {"IDLE", "WAITING_PAD", "ACTIVE", "COMPLETE", "FAULT"};
                Serial.printf("[Charge] Batt%d: %s → %s\n",
                              batt + 1, stateNames[(int)currentFsm], stateNames[(int)nextState]);
                if (commLost) {
                    Serial.printf("[Charge] Batt%d: ESP-NOW watchdog — comm lost!\n", batt + 1);
                }
                localState[batt] = nextState;
            }

            g_state.chargeState[batt] = nextState;

            // ── MOSFET control ────────────────────────────────────────────
            bool shouldBeOn = (nextState == ChargeFsmState::CHARGE_ACTIVE);
            if (shouldBeOn != g_state.mosfetOn[batt]) {
                if (shouldBeOn) {
                    if (batt == 0) g_app.mosfet1().turnOn();
                    else           g_app.mosfet2().turnOn();
                    Serial.printf("[Charge] Batt%d: MOSFET ON — charging started\n", batt + 1);
                } else {
                    if (batt == 0) g_app.mosfet1().turnOff();
                    else           g_app.mosfet2().turnOff();
                    Serial.printf("[Charge] Batt%d: MOSFET OFF\n", batt + 1);
                }
                g_state.mosfetOn[batt] = shouldBeOn;
            }

            g_state.give();
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

// ============================================================================
//  espnowTaskFn — receive parking status from entrance/exit
// ============================================================================
void App::espnowTaskFn(void* pvParams) {
    Serial.println(F("[espnowTask] Started on Core 1"));

    while (!g_espnow.begin()) {
        Serial.println(F("[espnowTask] ESP-NOW init retry in 2s..."));
        vTaskDelay(pdMS_TO_TICKS(2000));
    }

    for (;;) {
        int processed = g_espnow.processReceivedMessages();
        if (processed == 0) {
            // Block until a message arrives (or timeout to check health)
            ESPNOWManager::RxMessage rx;
            if (xQueueReceive(g_espnow.getRxQueue(), &rx, pdMS_TO_TICKS(500)) == pdTRUE) {
                // Re-queue it — processReceivedMessages handles draining
                xQueueSendToFront(g_espnow.getRxQueue(), &rx, 0);
            }
        }
        // Yield briefly
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

// ============================================================================
//  displayTaskFn — serial print formatted table every 2 seconds
// ============================================================================
void App::displayTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(2000);

    Serial.println(F("[displayTask] Started on Core 1"));

    // ── Print header once ─────────────────────────────────────────────────
    Serial.println(F("┌───────┬───────┬──────────┬──────────┬──────────┬──────────┬──────────┬──────────┬──────────┐"));
    Serial.println(F("│  Time │  Batt │ Voltage  │ Current  │  Power   │   SoC    │  State   │ Pad Car  │ Pad Down │"));
    Serial.println(F("│  (s)  │       │   (V)    │   (A)    │   (W)    │   (%)    │          │          │          │"));
    Serial.println(F("├───────┼───────┼──────────┼──────────┼──────────┼──────────┼──────────┼──────────┼──────────┤"));

    uint8_t rowCount = 0;

    for (;;) {
        SensorData d[2];
        ChargeFsmState fs[2];
        bool mosfet[2], carPres[2], padDown[2];
        int16_t count;
        uint32_t elapsed;

        if (g_state.take(200)) {
            memcpy(d,    g_state.batteryData, sizeof(d));
            memcpy(fs,   g_state.chargeState, sizeof(fs));
            memcpy(mosfet,    g_state.mosfetOn,       sizeof(mosfet));
            memcpy(carPres,   g_state.padCarPresent,   sizeof(carPres));
            memcpy(padDown,   g_state.padFullyDown,    sizeof(padDown));
            count   = g_state.carCount;
            elapsed = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
            g_state.give();
        } else {
            vTaskDelayUntil(&lastWakeTime, period);
            continue;
        }

        // Reprint header every 20 rows
        if (rowCount > 0 && rowCount % 20 == 0) {
            Serial.println();
            Serial.println(F("├───────┼───────┼──────────┼──────────┼──────────┼──────────┼──────────┼──────────┼──────────┤"));
        }

        const char* stateNames[] = {"IDLE", "WAIT_PAD", "ACTIVE", "DONE", "FAULT"};

        for (int b = 0; b < 2; b++) {
            const char* stateStr = stateNames[(int)fs[b]];
            if (mosfet[b]) stateStr = "CHARGING";  // override for active

            Serial.printf("│ %5u │ %5s │ %7.3f V │ %7.3f A │ %7.3f W │ %6.1f %% │ %-8s │    %c     │    %c     │\n",
                          elapsed,
                          d[b].label,
                          d[b].batteryVoltageV,
                          d[b].chargeCurrentA,
                          d[b].chargePowerW,
                          d[b].stateOfChargePct,
                          stateStr,
                          carPres[b] ? 'Y' : 'N',
                          padDown[b] ? 'Y' : 'N');
        }

        // ── Car count separator ───────────────────────────────────────────
        Serial.printf("│ %5s │ %5s │ %7s   │ %7s   │ %7s   │ %6s   │ %-8s │ Cars in  │ parking: │\n",
                      "", "", "", "", "", "", "");
        Serial.printf("│ %5s │ %5s │ %7s   │ %7s   │ %7s   │ %5d   │ %-8s │ parking  │  (net)   │\n",
                      "", "", "", "", "", count, "");

        Serial.println(F("├───────┼───────┼──────────┼──────────┼──────────┼──────────┼──────────┼──────────┼──────────┤"));
        rowCount++;

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

// ============================================================================
//  Helpers
// ============================================================================

float App::estimateSoC(float voltage) {
    if (voltage >= BATTERY_FULL_VOLTAGE)    return 100.0f;
    if (voltage <= BATTERY_CUTOFF_VOLTAGE)  return 0.0f;

    return (voltage - BATTERY_CUTOFF_VOLTAGE)
         / (BATTERY_FULL_VOLTAGE - BATTERY_CUTOFF_VOLTAGE)
         * 100.0f;
}
