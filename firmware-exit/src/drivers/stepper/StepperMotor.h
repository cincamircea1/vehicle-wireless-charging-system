#pragma once

#include <Arduino.h>

enum class Direction : uint8_t {
    CW  = 0,   // clockwise        → "down"
    CCW = 1,   // counter-clockwise → "up"
};

class StepperMotor {
public:
    /**
     * @param in1..in4  GPIO pin numbers wired to IN1–IN4 on the ULN2003 driver.
     *                  The order must match the ULN2003 silk-screen labels.
     */
    StepperMotor(uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4);

    /** Configure all four pins as OUTPUT and drive them LOW. */
    void begin();

    /**
     * Advance the motor by exactly one half-step in the requested direction.
     * Call repeatedly (with STEPPER_STEP_DELAY_MS between calls) to produce
     * continuous rotation.
     */
    void step(Direction dir);

    /** De-energise all coils to reduce heat when the motor is idle. */
    void deenergize();

private:
    uint8_t _pins[4];
    uint8_t _stepIndex;   // 0–7, current position in the half-step table

    // Half-step sequence for 28BYJ-48 (8 phases × 4 coils).
    static const uint8_t HALF_STEP_TABLE[8][4];
};
