#pragma once

// ============================================================================
//  firmware-charge — Dual Battery Charging Monitor
//
//  Hardware (per battery):
//    • IP2312 Li-Ion charging module (Type-C 5V in → 4.2V / 3A out)
//    • 1× Li-Ion 18650 3.7V 2500mAh (4.2V fully charged)
//    • DC 0-25V voltage sensor module (resistive divider 5:1) — parallel to battery
//    • ACS712 30A current sensor — series between charger & battery
//    • MOSFET E-Switch module (optocoupler, 3-12V ctrl) — charging on/off
//
//  Wiring overview (per battery):
//    USB 5V ──→ ESP32 VIN (always on)
//    USB 5V ──→ IP2312 Type-C input
//    IP2312 B+ ──→ ACS712 (IP+) → ACS712 (IP-) ──→ MOSFET (VIN) → MOSFET (VOUT) ──→ Battery (+)
//    IP2312 B- ──→ Battery (−)
//    Voltage sensor S (signal) ──→ ESP32 ADC
//    Voltage sensor + ──→ Battery (+) ,  Voltage sensor − ──→ Battery (−)
//    ACS712 VOUT ──→ ESP32 ADC
//    MOSFET control (SIG/IN) ──→ ESP32 GPIO
//
//  Pin assignments:
//    Battery 1 (near 3.3V/GND side):  MOSFET=GPIO32, V-sense=GPIO34, I-sense=GPIO35
//    Battery 2 (opposite side):       MOSFET=GPIO33, V-sense=GPIO36, I-sense=GPIO39
// ============================================================================

// ─── Battery 1 — MOSFET E-Switch ──────────────────────────────────────────
#define BATT1_MOSFET_CTRL_PIN     32

// ─── Battery 1 — Voltage Sensor (DC 0-25V, resistive divider) ─────────────
// ESP32 ADC1 channel: GPIO34 (ADC1_CH6) — input only, safe from boot straps.
#define BATT1_VOLTAGE_SENSOR_PIN  34

// ─── Battery 1 — ACS712 30A Current Sensor ────────────────────────────────
// ESP32 ADC1 channel: GPIO35 (ADC1_CH7) — input only.
#define BATT1_ACS712_PIN          35

// ─── Battery 2 — MOSFET E-Switch ──────────────────────────────────────────
#define BATT2_MOSFET_CTRL_PIN     33

// ─── Battery 2 — Voltage Sensor (DC 0-25V, resistive divider) ─────────────
// ESP32 ADC1 channel: GPIO36/VP (ADC1_CH0) — input only.
#define BATT2_VOLTAGE_SENSOR_PIN  36

// ─── Battery 2 — ACS712 30A Current Sensor ────────────────────────────────
// ESP32 ADC1 channel: GPIO39/VN (ADC1_CH3) — input only.
#define BATT2_ACS712_PIN          39

// ─── DHT22 / AM2302 Temperature & Humidity Sensor ─────────────────────────
// Single-wire data pin.  GPIO4 is free and adjacent to GPIO5.
// Requires 10kΩ external pull-up to 3.3V for reliable readings.
#define DHT22_PIN                 4

// ─── Sensor Calibration (shared by both batteries) ────────────────────────
// Voltage-divider ratio of the sensor module.
// For the common 0-25V module: (R1 + R2) / R2 = (30000 + 7500) / 7500 = 5.0
// Adjust if your module uses different resistors.
#define VOLTAGE_DIVIDER_RATIO  5.0f

// ACS712-30A: 66 mV per ampere  (30A variant)
// ACS712-20A: 100 mV/A
// ACS712-5A:  185 mV/A
#define ACS712_SENSITIVITY  0.066f   // V/A  (66 mV/A for 30A module)

// Supply voltage of the ACS712 (typically 5V from ESP32 VIN).
// The zero-current output is Vcc/2.
#define ACS712_VCC          5.0f

// ─── Battery Specifications (1× 18650 Li-Ion) ───────────────────────────────
#define BATTERY_CAPACITY_MAH    2500.0f   // nominal capacity
#define BATTERY_FULL_VOLTAGE    4.20f     // fully charged
#define BATTERY_NOMINAL_VOLTAGE 3.70f     // nominal
#define BATTERY_CUTOFF_VOLTAGE  3.00f     // discharged (safe cutoff)

// ─── Timing ──────────────────────────────────────────────────────────────────
// Interval between sensor readings & serial print (milliseconds).
#define READ_INTERVAL_MS    1000

// Number of ADC samples to average per reading (reduces noise).
#define ADC_SAMPLES         200
