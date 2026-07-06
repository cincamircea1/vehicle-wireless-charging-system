#pragma once

#include <Arduino.h>
#include "../config/config.h"
#include "../drivers/stepper/StepperMotor.h"
#include "../drivers/sensors/HCSR04.h"
#include "../drivers/communication/WifiMqttManager.h"
#include "SharedState.h"

// ============================================================================
//  App — firmware-exit application (FreeRTOS-based)
//
//  Task architecture:
//    sensorTask   (Core 0, 200ms):  Poll both HC-SR04 sensors
//    gateTask     (Core 0, 2ms):    Gate barrier FSM, non-blocking stepper
//    padTask      (Core 0, 2ms):    Charging pad lift, non-blocking stepper
//    mqttTask      (Core 1, 5s):     MQTT status publish + car count sync
// ============================================================================

class App {
public:
    void begin();

    // ── FreeRTOS task entry points ───────────────────────────────────────
    static void sensorTaskFn(void* pvParams);
    static void gateTaskFn(void* pvParams);
    static void padTaskFn(void* pvParams);
    static void mqttTaskFn(void* pvParams);

    // ── Hardware accessors ────────────────────────────────────────────────
    StepperMotor& stepper()    { return _stepper; }
    HCSR04&       hcsr04()     { return _hcsr04; }
    StepperMotor& padStepper() { return _padStepper; }
    HCSR04&       parkSensor() { return _parkSensor; }

private:
    // ── Barrier hardware ─────────────────────────────────────────────────
    StepperMotor _stepper{STEPPER1_IN1, STEPPER1_IN2, STEPPER1_IN3, STEPPER1_IN4};
    HCSR04       _hcsr04{HCSR04_1_TRIG, HCSR04_1_ECHO};

    // ── Parking spot #2 hardware ─────────────────────────────────────────
    StepperMotor _padStepper{STEPPER2_IN1, STEPPER2_IN2, STEPPER2_IN3, STEPPER2_IN4};
    HCSR04       _parkSensor{HCSR04_2_TRIG, HCSR04_2_ECHO};
};

// ── Global instances (defined in App.cpp) ────────────────────────────────────
extern App           g_app;
extern SharedState   g_state;
extern WifiMqttManager g_wifiMqtt;
