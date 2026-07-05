#pragma once

#include <Arduino.h>
#include "../config/config.h"
#include "../drivers/stepper/StepperMotor.h"
#include "../drivers/sensors/HCSR04.h"

enum class GateState : uint8_t {
    IDLE     = 0,   // Gate closed, monitoring for vehicles
    OPENING  = 1,   // Moving gate up (CCW), 90°
    OPEN     = 2,   // Gate fully open, waiting for car to pass
    CLOSING  = 3,   // Moving gate down (CW), 90°
};

class App {
public:
    void begin();
    void run();

private:
    // ── Barrier hardware ─────────────────────────────────────────────────
    StepperMotor _stepper{STEPPER1_IN1, STEPPER1_IN2, STEPPER1_IN3, STEPPER1_IN4};
    HCSR04       _hcsr04{HCSR04_1_TRIG, HCSR04_1_ECHO};

    GateState    _gateState        = GateState::IDLE;
    uint32_t     _phaseStartMs     = 0;
    uint32_t     _lastReadMs       = 0;
    uint32_t     _clearStartMs     = 0;   // when the path became clear of objects
    uint16_t     _stepCount        = 0;   // steps taken in current OPENING/CLOSING phase
    bool         _idleDeenergized  = false;

    // ── Parking spot #2 hardware ─────────────────────────────────────────
    StepperMotor _padStepper{STEPPER2_IN1, STEPPER2_IN2, STEPPER2_IN3, STEPPER2_IN4};
    HCSR04       _parkSensor{HCSR04_2_TRIG, HCSR04_2_ECHO};

    uint16_t     _parkStepPos      = 0;    // 0 = fully up, PAD_STEPS_TRAVEL = fully down
    bool         _parkCarPresent   = false; // last known car presence
    bool         _parkDeenergized  = true;
};
