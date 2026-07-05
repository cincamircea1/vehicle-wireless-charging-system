#include "StepperMotor.h"

// ─── Half-step sequence for 28BYJ-48 ─────────────────────────────────────────
// Each row is one phase: {IN1, IN2, IN3, IN4}
// CW traversal: index 0 → 1 → 2 → … → 7 → 0
// CCW traversal: index 0 → 7 → 6 → … → 1 → 0
const uint8_t StepperMotor::HALF_STEP_TABLE[8][4] = {
    {1, 0, 0, 0},   // phase 0
    {1, 1, 0, 0},   // phase 1
    {0, 1, 0, 0},   // phase 2
    {0, 1, 1, 0},   // phase 3
    {0, 0, 1, 0},   // phase 4
    {0, 0, 1, 1},   // phase 5
    {0, 0, 0, 1},   // phase 6
    {1, 0, 0, 1},   // phase 7
};

StepperMotor::StepperMotor(uint8_t in1, uint8_t in2, uint8_t in3, uint8_t in4)
    : _stepIndex(0)
{
    _pins[0] = in1;
    _pins[1] = in2;
    _pins[2] = in3;
    _pins[3] = in4;
}

void StepperMotor::begin() {
    for (uint8_t i = 0; i < 4; ++i) {
        pinMode(_pins[i], OUTPUT);
        digitalWrite(_pins[i], LOW);
    }
}

void StepperMotor::step(Direction dir) {
    if (dir == Direction::CW) {
        _stepIndex = (_stepIndex == 0) ? 7 : (_stepIndex - 1);
    } else {
        _stepIndex = (_stepIndex + 1) % 8;
    }

    for (uint8_t i = 0; i < 4; ++i) {
        digitalWrite(_pins[i], HALF_STEP_TABLE[_stepIndex][i]);
    }
}

void StepperMotor::deenergize() {
    for (uint8_t i = 0; i < 4; ++i) {
        digitalWrite(_pins[i], LOW);
    }
}
