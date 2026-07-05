#pragma once

#include <Arduino.h>

/**
 * DC 0-25V voltage sensor module driver.
 *
 * The module contains a resistive divider (typically 30k / 7.5k → ratio 5:1).
 * Connect the sensor input terminals in PARALLEL with the battery.
 * The signal pin outputs Vin / ratio — safe for ESP32 ADC (≤ 3.3V).
 */
class VoltageSensor {
public:
    /**
     * @param adcPin       ESP32 ADC pin connected to the sensor SIG output.
     * @param dividerRatio  (R1+R2)/R2 of the module.  Default 5.0 for 0-25V module.
     */
    explicit VoltageSensor(uint8_t adcPin, float dividerRatio = 5.0f);

    /** No special init needed beyond what Arduino ADC does automatically. */
    void begin();

    /**
     * Read the voltage after averaging @p samples ADC conversions.
     * @return Battery voltage in volts.
     */
    float readVoltage(uint16_t samples = 20);

private:
    uint8_t _adcPin;
    float   _dividerRatio;
};
