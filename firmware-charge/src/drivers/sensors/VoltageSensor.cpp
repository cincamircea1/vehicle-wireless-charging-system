#include "VoltageSensor.h"

VoltageSensor::VoltageSensor(uint8_t adcPin, float dividerRatio)
    : _adcPin(adcPin), _dividerRatio(dividerRatio)
{ }

void VoltageSensor::begin() {
    // ADC is handled by the Arduino framework automatically.
    // analogRead() / analogReadMilliVolts() use ADC1 with 11dB attenuation
    // (≈ 0 – 3.3 V range) by default on ESP32 Arduino core.
    pinMode(_adcPin, INPUT);

    // Warm up the ADC — the first few readings on ESP32 can be inaccurate.
    // Discard 5 dummy reads so the ADC settles before real measurements.
    for (int i = 0; i < 5; ++i) {
        analogReadMilliVolts(_adcPin);
        delay(5);
    }
}

float VoltageSensor::readVoltage(uint16_t samples) {
    uint32_t sumMv = 0;

    for (uint16_t i = 0; i < samples; ++i) {
        // analogReadMilliVolts gives calibrated mV — more accurate than raw ADC
        sumMv += analogReadMilliVolts(_adcPin);
        delayMicroseconds(100);
    }

    const float avgMv = static_cast<float>(sumMv) / static_cast<float>(samples);
    const float signalV = avgMv / 1000.0f;          // mV → V at ESP32 pin

    // Scale back up through the resistive divider
    return signalV * _dividerRatio;
}
