#pragma once

#include <Arduino.h>
#include "../config/config.h"
#include "../drivers/mosfet/MosfetSwitch.h"
#include "../drivers/sensors/VoltageSensor.h"
#include "../drivers/sensors/ACS712.h"
#include "../drivers/communication/ESPNOWManager.h"
#include "../../include/SensorData.h"
#include "SharedState.h"

// ============================================================================
//  App — firmware-charge application (FreeRTOS-based)
//
//  Task architecture:
//    sensorTask      (Core 0, 1s):     Read voltage/current sensors
//    chargeCtrlTask  (Core 0, 500ms):  Charge FSM + MOSFET control
//    espnowTask      (Core 1, event):  ESP-NOW receive status from peers
//    displayTask     (Core 1, 2s):     Serial print formatted table
// ============================================================================

class App {
public:
    void begin();

    // ── FreeRTOS task entry points ───────────────────────────────────────
    static void sensorTaskFn(void* pvParams);
    static void chargeCtrlTaskFn(void* pvParams);
    static void espnowTaskFn(void* pvParams);
    static void displayTaskFn(void* pvParams);

    // ── Hardware accessors (for tasks) ────────────────────────────────────
    MosfetSwitch&  mosfet1()        { return _mosfet1; }
    MosfetSwitch&  mosfet2()        { return _mosfet2; }
    VoltageSensor& voltageSensor1() { return _voltageSensor1; }
    VoltageSensor& voltageSensor2() { return _voltageSensor2; }
    ACS712&        currentSensor1() { return _currentSensor1; }
    ACS712&        currentSensor2() { return _currentSensor2; }

    // ── Helpers (used by tasks) ───────────────────────────────────────────
    static float estimateSoC(float voltage);

private:
    // ── Battery 1 Hardware ────────────────────────────────────────────────
    MosfetSwitch  _mosfet1{BATT1_MOSFET_CTRL_PIN};
    VoltageSensor _voltageSensor1{BATT1_VOLTAGE_SENSOR_PIN, VOLTAGE_DIVIDER_RATIO};
    ACS712        _currentSensor1{BATT1_ACS712_PIN, ACS712_SENSITIVITY, ACS712_VCC};

    // ── Battery 2 Hardware ───────────────────────────────────────────────
    MosfetSwitch  _mosfet2{BATT2_MOSFET_CTRL_PIN};
    VoltageSensor _voltageSensor2{BATT2_VOLTAGE_SENSOR_PIN, VOLTAGE_DIVIDER_RATIO};
    ACS712        _currentSensor2{BATT2_ACS712_PIN, ACS712_SENSITIVITY, ACS712_VCC};
};

// ── Global instances (defined in App.cpp) ────────────────────────────────────
extern App           g_app;
extern SharedState   g_state;
extern ESPNOWManager g_espnow;
