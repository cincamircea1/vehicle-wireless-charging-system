#include "ACS712.h"

ACS712::ACS712(uint8_t adcPin, float sensitivity, float vcc)
    : _adcPin(adcPin)
    , _sensitivity(sensitivity)
    , _zeroCurrentV(vcc / 2.0f)       // theoretical — will be overwritten by calibrateZeroPoint()
{ }

void ACS712::begin() {
    pinMode(_adcPin, INPUT);
    // Dummy read to warm up the ADC
    analogReadMilliVolts(_adcPin);
    delay(10);
}

void ACS712::calibrateZeroPoint(uint16_t samples) {
    uint32_t sumMv = 0;

    for (uint16_t i = 0; i < samples; ++i) {
        sumMv += analogReadMilliVolts(_adcPin);
        delayMicroseconds(200);
    }

    const float avgMv  = static_cast<float>(sumMv) / static_cast<float>(samples);
    _zeroCurrentV      = avgMv / 1000.0f;   // mV → V

    Serial.printf("[ACS712] GPIO%d zero-point calibrated: %.3f V  (theoretical: %.3f V)\n",
                  _adcPin, _zeroCurrentV, 5.0f / 2.0f);
}

float ACS712::readCurrent(uint16_t samples) {
    uint32_t sumMv = 0;

    for (uint16_t i = 0; i < samples; ++i) {
        sumMv += analogReadMilliVolts(_adcPin);
        delayMicroseconds(100);
    }

    const float avgMv = static_cast<float>(sumMv) / static_cast<float>(samples);
    const float vout  = avgMv / 1000.0f;            // mV → V at ESP32 pin

    // I = (Vout − Vzero_calibrated) / Sensitivity
    return (vout - _zeroCurrentV) / _sensitivity;
}

void ACS712::driftCompensate(float measuredCurrent) {
    // measuredCurrent = (Vout - _zeroCurrentV) / sensitivity
    // To make measuredCurrent → 0, we need to adjust _zeroCurrentV toward Vout.
    // correction = measuredCurrent * sensitivity = Vout - _zeroCurrentV
    // Apply 50% of the correction per call (EMA with α=0.5) for fast convergence.
    const float correction = measuredCurrent * _sensitivity;
    // Slow EMA (α=0.02) — tracks genuine thermal drift (~minutes)
    // without chasing per-sample ADC noise.
    _zeroCurrentV += correction * 0.02f;
}
