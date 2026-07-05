#pragma once

#include <stdint.h>

struct SensorData {
    // ── BME680 ───────────────────────────────────────────────────────────────
    float temperatureC = 0.0f;
    float humidityPct  = 0.0f;
    float pressureHPa  = 0.0f;
    float gasKOhms     = 0.0f;   // VOC gas resistance

    // ── GPS NEO-6M ───────────────────────────────────────────────────────────
    bool    gpsValid    = false;
    float   latitude    = 0.0f;
    float   longitude   = 0.0f;
    float   altitudeM   = 0.0f;
    float   speedKmh    = 0.0f;
    uint8_t satellites  = 0;

    // ── Soil Moisture ────────────────────────────────────────────────────────
    int   soilRaw = 0;      // raw 12-bit ADC value
    float soilPct = 0.0f;   // mapped 0-100 % moisture
    bool  soilWet = false;  // digital threshold output (LOW = wet)

    // ── Wind Speed ───────────────────────────────────────────────────────────
    int   windRaw     = 0;     // raw 12-bit ADC value
    float windSpeedMs = 0.0f;  // wind speed in m/s
    float windSpeedKmh = 0.0f; // wind speed in km/h

    // ── HC-SR04 Ultrasonic ───────────────────────────────────────────────────
    float distanceCm = 0.0f;       // distance to nearest object at barrier (cm)
    float parkDistanceCm = 0.0f;   // distance to car in charging spot #2 (cm)
};
