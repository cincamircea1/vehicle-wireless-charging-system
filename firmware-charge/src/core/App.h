#pragma once

#include <Arduino.h>
#include "../config/config.h"
#include "../drivers/mosfet/MosfetSwitch.h"
#include "../drivers/sensors/VoltageSensor.h"
#include "../drivers/sensors/ACS712.h"
#include "../../include/SensorData.h"

/**
 * Dual Battery Charging Monitor application.
 *
 * — Always keeps both MOSFETs ON (charging enabled).
 * — Reads voltage (parallel) & current (series) for both batteries
 *   every READ_INTERVAL_MS.
 * — Estimates state-of-charge from voltage.
 * — Prints a formatted summary to the Serial Monitor.
 */
class App {
public:
    void begin();
    void run();

private:
    // ── Battery 1 Hardware ────────────────────────────────────────────────
    MosfetSwitch  _mosfet1{BATT1_MOSFET_CTRL_PIN};
    VoltageSensor _voltageSensor1{BATT1_VOLTAGE_SENSOR_PIN, VOLTAGE_DIVIDER_RATIO};
    ACS712        _currentSensor1{BATT1_ACS712_PIN, ACS712_SENSITIVITY, ACS712_VCC};

    // ── Battery 2 Hardware ────────────────────────────────────────────────
    MosfetSwitch  _mosfet2{BATT2_MOSFET_CTRL_PIN};
    VoltageSensor _voltageSensor2{BATT2_VOLTAGE_SENSOR_PIN, VOLTAGE_DIVIDER_RATIO};
    ACS712        _currentSensor2{BATT2_ACS712_PIN, ACS712_SENSITIVITY, ACS712_VCC};

    uint32_t      _lastReadMs = 0;

    // ── Helpers ───────────────────────────────────────────────────────────
    void printHeader();
    void printReadings(const SensorData& data);
    void checkFull(float voltage, float current, const char* label) const;
    float estimateSoC(float voltage) const;
};
