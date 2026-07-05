#pragma once

/// Aggregate sensor readings for one battery at one sampling instant.
struct SensorData {
    const char* label;        // "Batt1" or "Batt2"
    float batteryVoltageV;    // [V]  measured by voltage sensor (parallel)
    float chargeCurrentA;     // [A]  measured by ACS712 (series)
    float chargePowerW;       // [W]  = voltage × current
    float stateOfChargePct;   // [%]  estimated from voltage (linear approx)
};
