#pragma once

#include <Arduino.h>

/**
 * HC-SR04 ultrasonic distance sensor driver.
 *
 * Measures distance by sending a 10 µs trigger pulse and timing the
 * echo response.  Range: ~2 cm – 400 cm with ±3 mm accuracy.
 */
class HCSR04 {
public:
    /**
     * @param trigPin  GPIO connected to the sensor TRIG pin.
     * @param echoPin  GPIO connected to the sensor ECHO pin.
     */
    HCSR04(uint8_t trigPin, uint8_t echoPin);

    /** Configure TRIG as OUTPUT (LOW) and ECHO as INPUT. */
    void begin();

    /**
     * Trigger a single measurement and return the distance in centimetres.
     * Returns 0.0f on timeout (no echo received, usually > 400 cm).
     */
    float measureCm();

private:
    uint8_t _trigPin;
    uint8_t _echoPin;

    static constexpr uint32_t TIMEOUT_US = 30000;  // ~510 cm worst-case
};
