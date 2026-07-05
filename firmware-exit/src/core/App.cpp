#include "App.h"

void App::begin() {
    Serial.begin(115200);
    Serial.println("[Exit-Gate] Booting exit barrier controller...");

    _stepper.begin();
    _stepper.deenergize();          // gate starts closed, coils off
    _hcsr04.begin();

    _padStepper.begin();
    _padStepper.deenergize();       // pad starts up, coils off
    _parkSensor.begin();

    _idleDeenergized  = true;
    _parkDeenergized  = true;
    _parkStepPos      = 0;
    _phaseStartMs     = millis();
    _lastReadMs       = millis();

    Serial.println("[Exit-Gate] IDLE — waiting for vehicle...");
    Serial.println("[Park-2]  Pad up — monitoring spot #2...");
}

void App::run() {
    const uint32_t now = millis();

    // ── HC-SR04 distance measurement (every 1000 ms) ──────────────────────
    if (now - _lastReadMs >= 1000) {
        _lastReadMs = now;
        const float dist = _hcsr04.measureCm();
        if (dist > 0.0f) {
            Serial.printf("[Barrier-SR04] Distance: %.1f cm\n", dist);
        } else {
            Serial.println("[Barrier-SR04] Out of range");
        }

        // ── IDLE: check if a vehicle is close enough to open the gate ─────
        if (_gateState == GateState::IDLE && dist > 0.0f && dist < GATE_TRIGGER_CM) {
            Serial.printf("[Exit-Gate] Vehicle detected at %.1f cm — OPENING!\n", dist);
            _gateState    = GateState::OPENING;
            _stepCount    = 0;
            _phaseStartMs = now;
            _clearStartMs = 0;
        }

        // ── OPEN: track when the path becomes clear ───────────────────────
        if (_gateState == GateState::OPEN) {
            const bool objectPresent = (dist > 0.0f && dist < GATE_TRIGGER_CM);
            if (objectPresent) {
                _clearStartMs = 0;   // reset — car still in the way
            } else if (_clearStartMs == 0) {
                _clearStartMs = now; // path just became clear, start timer
                Serial.println("[Exit-Gate] Path clear — counting down to close...");
            }
        }

        // ── Parking sensor: track car presence ──────────────────────────
        const float parkDist = _parkSensor.measureCm();
        _parkCarPresent = (parkDist > 0.0f && parkDist < PARK_TRIGGER_CM);
        if (parkDist > 0.0f) {
            Serial.printf("[Park-2-SR04] Distance: %.1f cm  pos: %u/%u\n",
                          parkDist, _parkStepPos, PAD_STEPS_TRAVEL);
        } else {
            Serial.println("[Park-2-SR04] Out of range");
        }
    }

    switch (_gateState) {
    // ──────────────────────────────────────────────────────────────────────
    case GateState::IDLE:
        // Nothing to do — sensor polling above handles detection.
        break;

    // ──────────────────────────────────────────────────────────────────────
    case GateState::OPENING:
        if (_stepCount < GATE_STEPS_90) {
            _stepper.step(Direction::CW);    // raise barrier
            ++_stepCount;
            delay(STEPPER_STEP_DELAY_MS);
        } else {
            _stepper.deenergize();
            Serial.println("[Exit-Gate] OPEN — waiting for car to pass...");
            _gateState    = GateState::OPEN;
            _phaseStartMs = now;
        }
        break;

    // ──────────────────────────────────────────────────────────────────────
    case GateState::OPEN:
        // Close only after the path has been clear for GATE_OPEN_MS ms
        if (_clearStartMs != 0 && now - _clearStartMs >= GATE_OPEN_MS) {
            Serial.println("[Exit-Gate] CLOSING...");
            _gateState    = GateState::CLOSING;
            _stepCount    = 0;
            _phaseStartMs = now;
        }
        break;

    // ──────────────────────────────────────────────────────────────────────
    case GateState::CLOSING:
        if (_stepCount < GATE_STEPS_90) {
            _stepper.step(Direction::CCW);   // lower barrier
            ++_stepCount;
            delay(STEPPER_STEP_DELAY_MS);
        } else {
            _stepper.deenergize();
            Serial.println("[Exit-Gate] IDLE — waiting for vehicle...");
            _gateState        = GateState::IDLE;
            _idleDeenergized  = true;
        }
        break;
    }

    // ── Parking Pad #2: follow the sensor ─────────────────────────────────
    // Car present → step down.  Car gone → step back up by same amount.
    if (_parkCarPresent && _parkStepPos < PAD_STEPS_TRAVEL) {
        _padStepper.step(Direction::CCW);  // lower pad (CCW = down)
        ++_parkStepPos;
        _parkDeenergized = false;
        delay(STEPPER_STEP_DELAY_MS);
    } else if (!_parkCarPresent && _parkStepPos > 0) {
        _padStepper.step(Direction::CW);   // lift pad (CW = up)
        --_parkStepPos;
        _parkDeenergized = false;
        delay(STEPPER_STEP_DELAY_MS);
    } else if (!_parkDeenergized) {
        _padStepper.deenergize();          // idle at endpoint
        _parkDeenergized = true;
    }
}
