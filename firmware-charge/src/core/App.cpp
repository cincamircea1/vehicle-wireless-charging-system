#include "App.h"
#include <ArduinoJson.h>

// ============================================================================
//  Global instances
// ============================================================================
SharedState      g_state;
WifiMqttManager  g_wifiMqtt;
App              g_app;

// ── Charge control constants ────────────────────────────────────────────────
#define CHARGE_FULL_VOLTAGE     4.18f   // V — terminate charging
#define CHARGE_TERM_CURRENT     0.05f   // A — C/50 termination current
#define CHARGE_OVER_VOLTAGE     4.25f   // V — fault threshold
#define CHARGE_OVER_CURRENT     3.00f   // A — fault threshold
#define ESPNOW_WATCHDOG_MS      10000   // ms — peer comm timeout
#define CURRENT_DEADBAND_A      0.25f   // A  — clamp idle current below this to 0
#define VOLTAGE_EMA_ALPHA       0.15f   // EMA smoothing for voltage (0–1, lower = smoother)
#define CURRENT_EMA_ALPHA       0.30f   // EMA smoothing for current (0–1, lower = smoother)
#define CURRENT_SCALE_FACTOR    1.0f    // 1.0 = real reading; tune if needed
#define DHT_READ_INTERVAL_MS    5000    // read DHT22 every 5 seconds
#define ENV_TEMP_MAX_C          60.0f   // °C — emergency stop above this
#define ENV_HUMIDITY_MAX_PCT    90.0f   // %  — emergency stop above this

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

    // ── Init DHT22 ─────────────────────────────────────────────────────
    _dhtSensor.begin();
    Serial.println(F("[Charge] DHT22 environment sensor initialised (GPIO4)."));

    Serial.println(F("[Charge] MOSFETs OFF — waiting for MQTT pad status."));
    Serial.println();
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

        // ── Read DHT22 (rate-limited — only actually reads every 5s) ────
        {
            static uint32_t lastDhtMs = 0;
            static uint8_t  dhtFailCount = 0;
            uint32_t nowMs = xTaskGetTickCount() * portTICK_PERIOD_MS;
            if (nowMs - lastDhtMs >= DHT_READ_INTERVAL_MS) {
                lastDhtMs = nowMs;
                float t, h;
                if (g_app.dhtSensor().read(t, h)) {
                    if (g_state.take(50)) {
                        g_state.envTemperature = t;
                        g_state.envHumidity    = h;
                        g_state.give();
                    }
                    dhtFailCount = 0;  // reset on success
                } else {
                    dhtFailCount++;
                    if (dhtFailCount <= 3 || dhtFailCount % 10 == 0) {
                        Serial.printf("[DHT22] Read failed (#%d) — check wiring / pull-up resistor on GPIO%d\n",
                                      dhtFailCount, DHT22_PIN);
                    }
                }
            }
        }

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

            // ── Voltage EMA filter — smooths ADC noise, snaps on step
            // changes >1.5V (battery inserted/removed) ─────────────
            static float v1Ema = 0.0f, v2Ema = 0.0f;
            static bool  vEmaInit = false;
            if (!vEmaInit) { v1Ema = v1c; v2Ema = v2c; vEmaInit = true; }
            else {
                if (fabsf(v1c - v1Ema) > 1.5f) v1Ema = v1c;
                else v1Ema = VOLTAGE_EMA_ALPHA * v1c + (1.0f - VOLTAGE_EMA_ALPHA) * v1Ema;

                if (fabsf(v2c - v2Ema) > 1.5f) v2Ema = v2c;
                else v2Ema = VOLTAGE_EMA_ALPHA * v2c + (1.0f - VOLTAGE_EMA_ALPHA) * v2Ema;
            }

            // ── Current EMA filter — smooths ACS712+ADC noise ────────
            // Same approach as voltage: low-pass filter to reject the
            // ±0.5 A of ADC/WiFi/EMI noise that buries the real signal.
            static float i1Ema = 0.0f, i2Ema = 0.0f;
            if (!vEmaInit) { i1Ema = i1; i2Ema = i2; }
            else {
                i1Ema = CURRENT_EMA_ALPHA * i1 + (1.0f - CURRENT_EMA_ALPHA) * i1Ema;
                i2Ema = CURRENT_EMA_ALPHA * i2 + (1.0f - CURRENT_EMA_ALPHA) * i2Ema;
            }

            // Continuous ACS712 zero-drift compensation when MOSFET is OFF
            // Use EMA-filtered current so drift tracks the smoothed signal,
            // not raw ADC noise.
            if (!g_state.mosfetOn[0]) g_app.currentSensor1().driftCompensate(i1Ema);
            if (!g_state.mosfetOn[1]) g_app.currentSensor2().driftCompensate(i2Ema);

            // ── Current deadband: clamp idle noise to exactly 0 ─────────
            float i1d = i1Ema;
            float i2d = i2Ema;
            if (!g_state.mosfetOn[0] && i1d > -CURRENT_DEADBAND_A && i1d < CURRENT_DEADBAND_A) i1d = 0.0f;
            if (!g_state.mosfetOn[1] && i2d > -CURRENT_DEADBAND_A && i2d < CURRENT_DEADBAND_A) i2d = 0.0f;

            // ── Normalize: flip negative to positive ──────────────────
            //   ACS712 zero-point may drift, making real charging current
            //   appear negative.  abs() recovers the magnitude so the
            //   display and coulomb counter always see a positive value.
            i1d = fabsf(i1d);
            i2d = fabsf(i2d);

            // ── Coulomb counting & SoC per battery ─────────────────────
            const float dtHours = READ_INTERVAL_MS / 3600000.0f;  // 1s → hours

            for (int b = 0; b < 2; b++) {
                float volt = (b == 0) ? v1Ema : v2Ema;
                float curr = (b == 0) ? i1Ema : i2Ema;  // EMA-filtered for coulomb counting
                curr = fabsf(curr);                       // normalize polarity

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

            // Apply scale factor to compensate ACS712-30A low sensitivity
            i1d *= CURRENT_SCALE_FACTOR;
            i2d *= CURRENT_SCALE_FACTOR;

            // Only report current when MOSFET is actually ON — otherwise
            // show 0.00A (noise has no meaning when charger is off).
            g_state.batteryData[0].batteryVoltageV  = v1Ema;
            g_state.batteryData[0].chargeCurrentA   = g_state.mosfetOn[0] ? i1d : 0.0f;
            g_state.batteryData[0].chargePowerW     = v1Ema * (g_state.mosfetOn[0] ? i1d : 0.0f);

            g_state.batteryData[1].batteryVoltageV  = v2Ema;
            g_state.batteryData[1].chargeCurrentA   = g_state.mosfetOn[1] ? i2d : 0.0f;
            g_state.batteryData[1].chargePowerW     = v2Ema * (g_state.mosfetOn[1] ? i2d : 0.0f);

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
            float voltage, current, envTemp, envHum;
            bool carPresent, padDown, envSafe;
            ChargeFsmState currentFsm;
            uint32_t lastStatusMs;

            if (!g_state.take(200)) break;

            voltage     = g_state.batteryData[batt].batteryVoltageV;
            current     = g_state.batteryData[batt].chargeCurrentA;
            carPresent  = g_state.padCarPresent[padIdx];
            padDown     = g_state.padFullyDown[padIdx];
            currentFsm  = g_state.chargeState[batt];
            envTemp     = g_state.envTemperature;
            envHum      = g_state.envHumidity;
            envSafe     = (envTemp < ENV_TEMP_MAX_C) && (envHum < ENV_HUMIDITY_MAX_PCT);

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
                if (carPresent && envSafe) {
                    nextState = ChargeFsmState::CHARGE_WAITING_PAD;
                }
                break;

            case ChargeFsmState::CHARGE_WAITING_PAD:
                if (!carPresent || !envSafe) {
                    nextState = ChargeFsmState::CHARGE_IDLE;  // car left or env unsafe
                } else if (padDown) {
                    nextState = ChargeFsmState::CHARGE_ACTIVE;
                }
                break;

            case ChargeFsmState::CHARGE_ACTIVE:
                // Environment safety — highest priority
                if (!envSafe) {
                    nextState = ChargeFsmState::CHARGE_IDLE;
                    Serial.printf("[Charge] Batt%d: ENV STOP — temp=%.1fC hum=%.0f%%\n",
                                  batt + 1, envTemp, envHum);
                }
                // Fault checks
                else if (voltage > CHARGE_OVER_VOLTAGE || current > CHARGE_OVER_CURRENT) {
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
                Serial.printf("[Charge] Batt%d: %s → %s (car=%d padDown=%d volt=%.2f)\n",
                              batt + 1, stateNames[(int)currentFsm], stateNames[(int)nextState],
                              carPresent, padDown, voltage);
                if (commLost) {
                    Serial.printf("[Charge] Batt%d: ESP-NOW watchdog — comm lost!\n", batt + 1);
                }
                localState[batt] = nextState;
            }

            // Periodic status every 10s so we can see why MOSFET won't start
            static uint8_t diagCounter = 0;
            if (++diagCounter >= 20) {
                diagCounter = 0;
                const char* stateNames[] = {"IDLE", "WAITING_PAD", "ACTIVE", "COMPLETE", "FAULT"};
                Serial.printf("[Diag] Batt%d: %s | car=%d padDown=%d volt=%.2f curr=%.3f commLost=%d\n",
                              batt + 1, stateNames[(int)nextState],
                              carPresent, padDown, voltage, current, commLost);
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
//  MQTT callbacks — receive spot status + car count from entrance/exit
// ============================================================================

static void onSpotStatus(const char* payload, uint8_t idx) {
    JsonDocument doc;
    if (deserializeJson(doc, payload)) return;
    if (g_state.take(100)) {
        g_state.padCarPresent[idx] = doc["occupied"] | false;
        g_state.padFullyDown[idx]  = doc["padFullyDown"] | false;
        g_state.padPosition[idx]   = doc["padPosition"] | 0;
        if (idx == 0) g_state.lastEntranceStatusMs = millis();
        else          g_state.lastExitStatusMs     = millis();
        Serial.printf("[MQTT] Spot%d: car=%d down=%d pos=%d\n",
                      idx + 1, g_state.padCarPresent[idx],
                      g_state.padFullyDown[idx], g_state.padPosition[idx]);
        g_state.give();
    }
}

// Single dispatch callback — routes by topic string
static void onMqttDispatch(const char* topic, const char* payload) {
    if (strstr(topic, "car-count")) {
        int16_t count = atoi(payload);
        if (g_state.take(100)) {
            g_state.carCount = count;
            Serial.printf("[MQTT] Car count: %d\n", count);
            g_state.give();
        }
    } else if (strstr(topic, "spot/1/status")) {
        onSpotStatus(payload, 0);
    } else if (strstr(topic, "spot/2/status")) {
        onSpotStatus(payload, 1);
    }
}

// ============================================================================
//  displayTaskFn — compact status line every 2 seconds
// ============================================================================
void App::displayTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(2000);

    Serial.println(F("[display] Compact status — V / A / SoC / State / Cars"));

    for (;;) {
        SensorData d[2];
        bool mosfet[2];
        int16_t count;
        uint32_t elapsed;
        float envTemp = 0.0f, envHum = 0.0f;

        if (g_state.take(200)) {
            memcpy(d,      g_state.batteryData, sizeof(d));
            memcpy(mosfet, g_state.mosfetOn,    sizeof(mosfet));
            count   = g_state.carCount;
            envTemp = g_state.envTemperature;
            envHum  = g_state.envHumidity;
            elapsed = xTaskGetTickCount() * portTICK_PERIOD_MS / 1000;
            g_state.give();
        } else {
            vTaskDelayUntil(&lastWakeTime, period);
            continue;
        }

        // Single printf — atomic, no interleaving with other tasks
        Serial.printf("[%3us] B1 %5.2fV %+6.2fA %4.0f%% %s | B2 %5.2fV %+6.2fA %4.0f%% %s | Cars:%d | %.1fC %.0f%%\n",
            elapsed,
            d[0].batteryVoltageV, d[0].chargeCurrentA, d[0].stateOfChargePct,
            mosfet[0] ? "CHG" : "IDLE",
            d[1].batteryVoltageV, d[1].chargeCurrentA, d[1].stateOfChargePct,
            mosfet[1] ? "CHG" : "IDLE",
            count,
            envTemp, envHum);

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

// ============================================================================
//  telemetryTaskFn — publish status JSON to MQTT every 5 seconds
// ============================================================================
void App::telemetryTaskFn(void* pvParams) {
    TickType_t lastWakeTime = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(5000);

    Serial.println(F("[telemetry] Started on Core 1"));

    g_wifiMqtt.begin();
    g_wifiMqtt.setCallback(onMqttDispatch);
    g_wifiMqtt.subscribe("smart-parking/spot/1/status");
    g_wifiMqtt.subscribe("smart-parking/spot/2/status");
    g_wifiMqtt.subscribe("smart-parking/car-count");
    Serial.println(F("[telemetry] WiFi+MQTT ready (publish + subscribe)"));

    uint32_t failCount = 0;

    for (;;) {
        JsonDocument doc;

        if (g_state.take(200)) {
            doc["carCount"]    = g_state.carCount;
            doc["temperature"] = g_state.envTemperature;
            doc["humidity"]    = g_state.envHumidity;
            doc["timestamp"]   = "2026-01-01T00:00:00Z";

            for (int s = 0; s < 2; s++) {
                const char* key = (s == 0) ? "spot1" : "spot2";
                doc[key]["occupied"]       = g_state.padCarPresent[s];
                doc[key]["actuator"]       = g_state.padFullyDown[s] ? "lowered" : "raised";
                doc[key]["voltage"]        = g_state.batteryData[s].batteryVoltageV;
                doc[key]["current"]        = g_state.batteryData[s].chargeCurrentA;
                doc[key]["batteryPercent"] = static_cast<int>(g_state.batteryData[s].stateOfChargePct);
                doc[key]["charging"]       = g_state.mosfetOn[s] ? "ENABLED" : "DISABLED";
            }

            g_state.give();
        }

        if (g_wifiMqtt.ensureConnected()) {
            char buffer[512];
            size_t len = serializeJson(doc, buffer, sizeof(buffer));
            if (len > 0 && len < sizeof(buffer)) {
                if (g_wifiMqtt.publishStatus(buffer)) {
                    failCount = 0;
                    // Success — silent (too noisy every 5s)
                } else {
                    failCount++;
                    if (failCount <= 3 || failCount % 10 == 0) {
                        Serial.printf("[telemetry] Publish FAILED (#%u)\n", failCount);
                    }
                }
            }
        } else {
            failCount++;
            if (failCount <= 3 || failCount % 10 == 0) {
                Serial.printf("[telemetry] MQTT disconnected (#%u)\n", failCount);
            }
        }

        vTaskDelayUntil(&lastWakeTime, period);
    }
}

// ============================================================================
//  Helpers
// ============================================================================

// Removed — use ocvToSoC() lookup table instead (see top of file).
