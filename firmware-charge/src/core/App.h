#pragma once

#include <Arduino.h>
#include "../config/config.h"
#include "../drivers/mosfet/MosfetSwitch.h"
#include "../drivers/sensors/VoltageSensor.h"
#include "../drivers/sensors/ACS712.h"
#include "../drivers/sensors/DHT22.h"
#include "../drivers/communication/WifiMqttManager.h"
#include "../../include/SensorData.h"
#include "SharedState.h"

// ============================================================================
//  App — firmware-charge application (FreeRTOS-based)
//
//  Task architecture:
//    sensorTask      (Core 0, 1s):     Read voltage/current sensors
//    chargeCtrlTask  (Core 0, 500ms):  Charge FSM + MOSFET control
//    telemetryTask  (Core 1, 5s):     MQTT publish + subscribe spot/car-count
//    displayTask     (Core 1, 2s):     Serial print compact status
// ============================================================================

class App {
public:
    void begin();

    // ── FreeRTOS task entry points ───────────────────────────────────────
    static void sensorTaskFn(void* pvParams);
    static void chargeCtrlTaskFn(void* pvParams);
    static void displayTaskFn(void* pvParams);
    static void telemetryTaskFn(void* pvParams);

    // ── Hardware accessors (for tasks) ────────────────────────────────────
    MosfetSwitch&  mosfet1()        { return _mosfet1; }
    MosfetSwitch&  mosfet2()        { return _mosfet2; }
    VoltageSensor& voltageSensor1() { return _voltageSensor1; }
    VoltageSensor& voltageSensor2() { return _voltageSensor2; }
    ACS712&        currentSensor1() { return _currentSensor1; }
    ACS712&        currentSensor2() { return _currentSensor2; }
    DhtSensor&     dhtSensor()      { return _dhtSensor; }

private:
    // ── Battery 1 Hardware ────────────────────────────────────────────────
    MosfetSwitch  _mosfet1{BATT1_MOSFET_CTRL_PIN};
    VoltageSensor _voltageSensor1{BATT1_VOLTAGE_SENSOR_PIN, VOLTAGE_DIVIDER_RATIO};
    ACS712        _currentSensor1{BATT1_ACS712_PIN, ACS712_SENSITIVITY, ACS712_VCC};

    // ── Battery 2 Hardware ───────────────────────────────────────────────
    MosfetSwitch  _mosfet2{BATT2_MOSFET_CTRL_PIN};
    VoltageSensor _voltageSensor2{BATT2_VOLTAGE_SENSOR_PIN, VOLTAGE_DIVIDER_RATIO};
    ACS712        _currentSensor2{BATT2_ACS712_PIN, ACS712_SENSITIVITY, ACS712_VCC};

    // ── Environment Sensor ────────────────────────────────────────────────
    DhtSensor     _dhtSensor{DHT22_PIN};
};

// ── Global instances (defined in App.cpp) ────────────────────────────────────
extern App           g_app;
extern SharedState   g_state;
extern WifiMqttManager g_wifiMqtt;
