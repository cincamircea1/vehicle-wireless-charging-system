#pragma once

#include <Arduino.h>

/**
 * ACS712 Hall-effect current sensor driver (30A variant).
 *
 * Connected in SERIES between charging module and battery.
 * VOUT = Vcc/2 + I_load × Sensitivity
 *
 * For ACS712-30A: Sensitivity = 66 mV/A, zero-current output = Vcc/2.
 *
 * ⚠ ESP32 ADC max input is ~3.3V.  The 30A variant outputs up to
 *   Vcc/2 + 30×0.066 = 2.5+1.98 = 4.48V at 30A — this exceeds the ADC
 *   limit.  The driver clamps the reading safely; in practice battery
 *   charging currents are well below 3A, keeping VOUT near 2.5V ± 0.2V.
 */
class ACS712 {
public:
    /**
     * @param adcPin       ESP32 ADC pin connected to ACS712 VOUT.
     * @param sensitivity  Volts per ampere (0.066 for 30A, 0.100 for 20A, 0.185 for 5A).
     * @param vcc          Supply voltage of the ACS712 module (typ. 5.0V).
     */
    explicit ACS712(uint8_t adcPin, float sensitivity = 0.066f, float vcc = 5.0f);

    /** No special init needed. */
    void begin();

    /**
     * Auto-calibrate the zero-current offset.
     * Call this ONCE at boot when you are CERTAIN no current is flowing
     * (MOSFET OFF, no load). Reads N samples and stores the average as
     * the true zero-point, overriding the theoretical Vcc/2 value.
     */
    void calibrateZeroPoint(uint16_t samples = 100);

    /**
     * Read the current after averaging @p samples ADC conversions.
     * Positive → current flows INTO battery (charging).
     * Negative → current flows OUT of battery (discharging).
     * @return Current in amperes.
     */
    float readCurrent(uint16_t samples = 20);

    /**
     * Continuous drift compensation.
     * Call every sensor cycle when MOSFET is OFF (known zero current).
     * Slowly nudges _zeroCurrentV to converge measured→0 using EMA.
     */
    void driftCompensate(float measuredCurrent);

private:
    uint8_t _adcPin;
    float   _sensitivity;    // V/A
    float   _zeroCurrentV;   // calibrated V at zero current
};
