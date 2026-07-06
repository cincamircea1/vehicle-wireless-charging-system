#include "DHT22.h"

DhtSensor::DhtSensor(uint8_t dataPin)
    : _dht(dataPin, DHT22)
    , _lastReadMs(0)
{ }

void DhtSensor::begin() {
    _dht.begin();
}

bool DhtSensor::read(float& temperature, float& humidity) {
    // ── Rate-limit: DHT22 can only be sampled every 2 seconds ──────────
    uint32_t now = millis();
    if (now - _lastReadMs < MIN_INTERVAL_MS) {
        return false;  // too soon, caller should use cached values
    }
    _lastReadMs = now;

    float t = _dht.readTemperature();
    float h = _dht.readHumidity();

    if (isnan(t) || isnan(h)) {
        return false;
    }

    temperature = t;
    humidity    = h;
    return true;
}
