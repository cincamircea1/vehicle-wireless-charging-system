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
#define CURRENT_DEADBAND_A      0.15f   // A  — clamp idle current below this to 0
#define VOLTAGE_EMA_ALPHA       0.15f   // EMA smoothing for voltage (0–1, lower = smoother)

// ── OCV → SoC lookup table (21 points, 5% steps) ────────────────────────────
// Based on typical Li-Ion 18650 discharge curve at 25°C.
// Index i → i×5 % SoC.  Values in millivolts.
static const uint16_t SOC_CURVE_MV[] PROGMEM = {
    3000,  //  0% (cutoff)
    3400,  //  5%
    3500,  // 10%
    3570,  // 15%
    3620,  // 20%
    3660,  // 25%
    3700,  // 30%
    3730,  // 35%
    3760,  // 40%
    3790,  // 45%
    3820,  // 50%
    3850,  // 55%
    3880,  // 60%
    3920,  // 65%
    3960,  // 70%
    4010,  // 75%
    4060,  // 80%
    4130,  // 85%
    4200,  // 90%
    4200,  // 95% (flat — CV phase)
    4200   // 100%
};
static const uint8_t SOC_STEPS = sizeof(SOC_CURVE_MV) / sizeof(SOC_CURVE_MV[0]);

/// OCV voltage → State-of-Charge via lookup table with linear interpolation.
static float ocvToSoC(float voltage_V) {
    uint16_t mv = static_cast<uint16_t>(voltage_V * 1000.0f);
    if (mv <= SOC_CURVE_MV[0])             return 0.0f;
    if (mv >= SOC_CURVE_MV[SOC_STEPS - 1]) return 100.0f;

    for (uint8_t i = 1; i < SOC_STEPS; i++) {
        if (mv <= SOC_CURVE_MV[i]) {
            float low  = static_cast<float>(SOC_CURVE_MV[i - 1]);
            float high = static_cast<float>(SOC_CURVE_MV[i]);
            float frac = (static_cast<float>(mv) - low) / (high - low);
            return static_cast<float>(i - 1) * 5.0f + frac * 5.0f;
        }
    }
    return 100.0f;
}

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

    // ── Auto-calibrate ACS712 zero-point ─────────────────────────────────
    // MOSFETs are OFF → guaranteed zero current.  Sample 100× to get
    // the true Vcc/2 offset for each sensor.
    Serial.println(F("[Charge] Calibrating ACS712 zero-point (MOSFETs OFF)..."));
    _currentSensor1.calibrateZeroPoint(100);
    _currentSensor2.calibrateZeroPoint(100);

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

    // Discard first 2 readings — ADC needs time to settle after WiFi init
    uint8_t startupSkip = 2;

    for (;;) {
        // ── Read Battery 1 ────────────────────────────────────────────────
        float v1 = g_app.voltageSensor1().readVoltage(ADC_SAMPLES);
        float i1 = g_app.currentSensor1().readCurrent(ADC_SAMPLES);

        // ── Read Battery 2 ────────────────────────────────────────────────
        float v2 = g_app.voltageSensor2().readVoltage(ADC_SAMPLES);
        float i2 = g_app.currentSensor2().readCurrent(ADC_SAMPLES);

        // ── Update shared state ───────────────────────────────────────────
        if (g_state.take(200)) {
            // Skip first 2 cycles — ADC still settling after WiFi/ESP-NOW init
            if (startupSkip > 0) {
                startupSkip--;
                g_state.give();
                vTaskDelayUntil(&lastWakeTime, period);
                continue;
            }
            // Voltage: clamp readings below 1.0V to 0 (floating/disconnected pin
            // produces ~0.7V noise; a real Li-Ion battery is never below ~2.8V)
            float v1c = (v1 < 1.0f) ? 0.0f : v1;
            float v2c = (v2 < 1.0f) ? 0.0f : v2;

            // ── Voltage EMA filter — smooths ADC noise ─────────────────
            static float v1Ema = 0.0f, v2Ema = 0.0f;
            static bool  vEmaInit = false;
            if (!vEmaInit) { v1Ema = v1c; v2Ema = v2c; vEmaInit = true; }
            else {
                v1Ema = VOLTAGE_EMA_ALPHA * v1c + (1.0f - VOLTAGE_EMA_ALPHA) * v1Ema;
                v2Ema = VOLTAGE_EMA_ALPHA * v2c + (1.0f - VOLTAGE_EMA_ALPHA) * v2Ema;
            }

            // Continuous ACS712 zero-drift compensation when MOSFET is OFF
            if (!g_state.mosfetOn[0]) g_app.currentSensor1().driftCompensate(i1);
            if (!g_state.mosfetOn[1]) g_app.currentSensor2().driftCompensate(i2);

            // ── Current deadband: clamp idle noise to exactly 0 ─────────
            float i1d = i1;
            float i2d = i2;
            if (!g_state.mosfetOn[0] && i1d > -CURRENT_DEADBAND_A && i1d < CURRENT_DEADBAND_A) i1d = 0.0f;
            if (!g_state.mosfetOn[1] && i2d > -CURRENT_DEADBAND_A && i2d < CURRENT_DEADBAND_A) i2d = 0.0f;

            // ── Coulomb counting & SoC per battery ─────────────────────
            const float dtHours = READ_INTERVAL_MS / 3600000.0f;  // 1s → hours

            for (int b = 0; b < 2; b++) {
                float volt = (b == 0) ? v1Ema : v2Ema;
                float curr = (b == 0) ? i1   : i2;   // raw current for coulomb counting

                if (volt < 1.0f) {
                    // No battery — reset coulomb accumulator
                    g_state.coulombMah[b] = 0.0f;
                    g_state.ocvSocPct[b]  = 0.0f;
                    g_state.batteryData[b].stateOfChargePct = 0.0f;
                } else if (g_state.mosfetOn[b]) {
                    // ══ CHARGING — integrate current (coulomb counting) ══
                    float mAhThisCycle = curr * 1000.0f * dtHours;
                    g_state.coulombMah[b] += mAhThisCycle;

                    // Detect MOSFET OFF→ON transition: capture OCV baseline
                    if (!g_state.prevMosfetOn[b]) {
                        g_state.ocvSocPct[b]  = ocvToSoC(volt);
                        g_state.coulombMah[b] = 0.0f;
                        Serial.printf("[Coulomb] Batt%d charge start — OCV-SoC %.1f%% (%.3fV)\n",
                                      b + 1, g_state.ocvSocPct[b], volt);
                    }

                    float soc = g_state.ocvSocPct[b]
                              + (g_state.coulombMah[b] / BATTERY_CAPACITY_MAH) * 100.0f;
                    if (soc < 0.0f) soc = 0.0f;
                    if (soc > 100.0f) soc = 100.0f;
                    g_state.batteryData[b].stateOfChargePct = soc;
                } else {
                    // ══ IDLE — use OCV lookup (battery at rest) ══
                    float ocvSoc = ocvToSoC(volt);
                    g_state.batteryData[b].stateOfChargePct = ocvSoc;
                    g_state.ocvSocPct[b] = ocvSoc;  // keep baseline current
                }

                // Track previous MOSFET state for transition detection
                g_state.prevMosfetOn[b] = g_state.mosfetOn[b];
            }

            g_state.batteryData[0].batteryVoltageV  = v1Ema;
            g_state.batteryData[0].chargeCurrentA   = i1d;
            g_state.batteryData[0].chargePowerW     = v1Ema * i1d;

            g_state.batteryData[1].batteryVoltageV  = v2Ema;
            g_state.batteryData[1].chargeCurrentA   = i2d;
            g_state.batteryData[1].chargePowerW     = v2Ema * i2d;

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

            // ── Battery-removed detection (safety net) ────────────────────
            // A real Li-Ion is never below ~2.8V.  If voltage drops under
            // 2.0V the battery was physically unplugged — force IDLE so the
            // MOSFET doesn't drive into an open circuit.
            if (voltage < 2.0f && nextState != ChargeFsmState::CHARGE_IDLE
                && nextState != ChargeFsmState::CHARGE_FAULT) {
                nextState = ChargeFsmState::CHARGE_IDLE;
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

// Removed — use ocvToSoC() lookup table instead (see top of file).
