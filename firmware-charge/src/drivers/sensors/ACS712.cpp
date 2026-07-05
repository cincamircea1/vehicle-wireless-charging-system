#include "ACS712.h"

ACS712::ACS712(uint8_t adcPin, float sensitivity, float vcc)
    : _adcPin(adcPin)
    , _sensitivity(sensitivity)
    , _zeroCurrentV(vcc / 2.0f)
{ }

void ACS712::begin() {
    pinMode(_adcPin, INPUT);
}

float ACS712::readCurrent(uint16_t samples) {
    uint32_t sumMv = 0;

    for (uint16_t i = 0; i < samples; ++i) {
        sumMv += analogReadMilliVolts(_adcPin);
        delayMicroseconds(100);
    }

    const float avgMv = static_cast<float>(sumMv) / static_cast<float>(samples);
    const float vout  = avgMv / 1000.0f;            // mV → V at ESP32 pin

    // I = (Vout − Vzero) / Sensitivity
    return (vout - _zeroCurrentV) / _sensitivity;
}
