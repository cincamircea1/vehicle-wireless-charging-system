#include "HCSR04.h"

HCSR04::HCSR04(uint8_t trigPin, uint8_t echoPin)
    : _trigPin(trigPin), _echoPin(echoPin)
{ }

void HCSR04::begin() {
    pinMode(_trigPin, OUTPUT);
    pinMode(_echoPin, INPUT);
    digitalWrite(_trigPin, LOW);
}

float HCSR04::measureCm() {
    // ── Send 10 µs trigger pulse ──────────────────────────────────────────
    digitalWrite(_trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(_trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(_trigPin, LOW);

    // ── Measure echo pulse duration ───────────────────────────────────────
    const uint32_t duration = pulseIn(_echoPin, HIGH, TIMEOUT_US);

    if (duration == 0) {
        return 0.0f;   // timeout – no object in range
    }

    // Speed of sound ≈ 343 m/s → 58.2 µs per cm (round trip → /2 is baked in)
    return static_cast<float>(duration) / 58.2f;
}
