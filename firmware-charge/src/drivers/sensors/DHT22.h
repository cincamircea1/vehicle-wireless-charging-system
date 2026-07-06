#pragma once

#include <Arduino.h>
#include <DHT.h>

/**
 * DHT22 / AM2302 driver for ESP32 — wraps the Adafruit DHT library.
 *
 * Wiring:  VCC → 3.3V,  DATA → GPIO,  GND → GND
 *          (4.7–10 kΩ external pull-up on DATA strongly recommended.)
 */
class DhtSensor {
public:
    /**
     * @param dataPin  ESP32 GPIO connected to DHT22 DATA line.
     */
    explicit DhtSensor(uint8_t dataPin);

    /** Initialise the sensor. */
    void begin();

    /**
     * Read temperature and humidity from the sensor.
     * Blocks for ~25 ms during the read sequence.
     *
     * @param[out] temperature  Degrees Celsius (e.g. 25.3).
     * @param[out] humidity     Relative humidity % (e.g. 52.1).
     * @return true on successful read + checksum, false on timeout / bad CRC.
     */
    bool read(float& temperature, float& humidity);

private:
    DHT      _dht;
    uint32_t _lastReadMs;

    static constexpr uint32_t MIN_INTERVAL_MS = 2000;
};
