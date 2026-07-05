#include "App.h"

// ============================================================================
//  App::begin  —  one-time initialisation
// ============================================================================
void App::begin() {
    Serial.begin(115200);
    delay(500);   // let the USB-serial bridge settle
    Serial.println();
    Serial.println(F("╔══════════════════════════════════════════════════════╗"));
    Serial.println(F("║   DUAL BATTERY CHARGING MONITOR — firmware-charge   ║"));
    Serial.println(F("║   ESP32 NodeMCU-32S  |  IP2312  |  2× 18650        ║"));
    Serial.println(F("╚══════════════════════════════════════════════════════╝"));
    Serial.println();

    // ── Battery 1 ────────────────────────────────────────────────────────
    _mosfet1.begin();
    _voltageSensor1.begin();
    _currentSensor1.begin();
    _mosfet1.turnOn();

    // ── Battery 2 ────────────────────────────────────────────────────────
    _mosfet2.begin();
    _voltageSensor2.begin();
    _currentSensor2.begin();
    _mosfet2.turnOn();

    Serial.println(F("[MOSFET]  Batt1 ON  |  Batt2 ON  — charging paths enabled."));
    Serial.println();

    _lastReadMs = millis();
    printHeader();
}

// ============================================================================
//  App::run  —  called repeatedly from loop()
// ============================================================================
void App::run() {
    const uint32_t now = millis();

    if (now - _lastReadMs >= READ_INTERVAL_MS) {
        _lastReadMs = now;

        // ── Battery 1 ────────────────────────────────────────────────────
        const float v1 = _voltageSensor1.readVoltage(ADC_SAMPLES);
        const float i1 = _currentSensor1.readCurrent(ADC_SAMPLES);

        SensorData data1;
        data1.label             = "Batt1";
        data1.batteryVoltageV   = v1;
        data1.chargeCurrentA    = i1;
        data1.chargePowerW      = v1 * i1;
        data1.stateOfChargePct  = estimateSoC(v1);

        // ── Battery 2 ────────────────────────────────────────────────────
        const float v2 = _voltageSensor2.readVoltage(ADC_SAMPLES);
        const float i2 = _currentSensor2.readCurrent(ADC_SAMPLES);

        SensorData data2;
        data2.label             = "Batt2";
        data2.batteryVoltageV   = v2;
        data2.chargeCurrentA    = i2;
        data2.chargePowerW      = v2 * i2;
        data2.stateOfChargePct  = estimateSoC(v2);

        // ── Print both ───────────────────────────────────────────────────
        printReadings(data1);
        printReadings(data2);

        // ── Safety notes ─────────────────────────────────────────────────
        checkFull(v1, i1, "Batt1");
        checkFull(v2, i2, "Batt2");
    }
}

// ============================================================================
//  Helpers
// ============================================================================

void App::printHeader() {
    Serial.println(F("┌───────┬───────┬──────────┬──────────┬──────────┬──────────┐"));
    Serial.println(F("│  Time │  Batt │ Voltage  │ Current  │  Power   │   SoC    │"));
    Serial.println(F("│  (s)  │       │   (V)    │   (A)    │   (W)    │   (%)    │"));
    Serial.println(F("├───────┼───────┼──────────┼──────────┼──────────┼──────────┤"));
}

void App::printReadings(const SensorData& data) {
    const uint32_t elapsed = millis() / 1000;   // seconds since boot

    // Reprint header every 20 rows so the terminal stays readable
    static uint8_t rowCount = 0;
    if (rowCount > 0 && rowCount % 20 == 0) {
        Serial.println();
        printHeader();
    }
    ++rowCount;

    Serial.printf("│ %5u │ %5s │ %7.3f V │ %7.3f A │ %7.3f W │ %6.1f %% │\n",
                  elapsed,
                  data.label,
                  data.batteryVoltageV,
                  data.chargeCurrentA,
                  data.chargePowerW,
                  data.stateOfChargePct);
}

void App::checkFull(float voltage, float current, const char* label) const {
    if (voltage >= BATTERY_FULL_VOLTAGE - 0.02f && current > 0.05f) {
        Serial.printf("  ⚠  %s appears fully charged — current still flowing.\n", label);
        Serial.println(F("     IP2312 should terminate charging automatically (CC/CV)."));
    }
}

float App::estimateSoC(float voltage) const {
    if (voltage >= BATTERY_FULL_VOLTAGE)    return 100.0f;
    if (voltage <= BATTERY_CUTOFF_VOLTAGE)  return 0.0f;

    return (voltage - BATTERY_CUTOFF_VOLTAGE)
         / (BATTERY_FULL_VOLTAGE - BATTERY_CUTOFF_VOLTAGE)
         * 100.0f;
}
