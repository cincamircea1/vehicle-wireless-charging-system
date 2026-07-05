#pragma once

// ─── Stepper Motor (28BYJ-48 + ULN2003) ──────────────────────────────────────
// ULN2003 driver pins — change here if your wiring differs.
// NOTE: GPIO 21/22 are the default ESP32 I2C SDA/SCL.
//       If I2C peripherals are added later, move these to 25/26/32/33.
#define STEPPER_IN1  18
#define STEPPER_IN2  19
#define STEPPER_IN3  21
#define STEPPER_IN4  22

// Delay between individual half-steps (milliseconds).
// 28BYJ-48 minimum reliable delay under load: ~2 ms.
// Increase to 3–4 if the motor hums but doesn't rotate.
#define STEPPER_STEP_DELAY_MS  2

// ─── Gate Barrier ───────────────────────────────────────────────────────────
// 28BYJ-48 half-step mode: 4096 steps per full revolution → 1024 steps = 90°
#define GATE_STEPS_90     1024

// How long the gate stays open for the car to pass (milliseconds).
#define GATE_OPEN_MS       2500

// Distance threshold to trigger the gate (centimetres).
#define GATE_TRIGGER_CM    4.0f

// ─── HC-SR04 #1 — Barrier Sensor ────────────────────────────────────────────
// GPIO 26 = TRIG, GPIO 27 = ECHO  (both free on NodeMCU-32S)
#define HCSR04_TRIG  26
#define HCSR04_ECHO  27

// ─── Stepper Motor #2 — Charging Pad Lift (28BYJ-48 + ULN2003) ──────────────
// 32, 33, 25, 14 are all on the same header row for clean wiring.
#define STEPPER2_IN1  32
#define STEPPER2_IN2  33
#define STEPPER2_IN3  25
#define STEPPER2_IN4  14

// ─── HC-SR04 #2 — Parking Spot Sensor ───────────────────────────────────────
#define HCSR04_2_TRIG  13  // clean GPIO, no boot-strapping (GPIO 5 is not safe)
#define HCSR04_2_ECHO  4   // standard GPIO, 5V-tolerant (unlike GPIO 34)

// ─── Parking / Charging Pad ──────────────────────────────────────────────────
// Distance threshold to detect a car in the charging spot (cm).
#define PARK_TRIGGER_CM      10.0f

// 28BYJ-48 half-step: 4096 steps/rev → 2048 steps = 180° (pad full travel).
#define PAD_STEPS_TRAVEL      2048
