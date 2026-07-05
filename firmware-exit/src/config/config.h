#pragma once

// ============================================================================
//  firmware-exit — EXIT barrier controller (2 steppers, 2 HC-SR04)
//  Pin assignments optimised for the NodeMCU-32S header row that carries
//  3V3, GND, and GPIO15 (right-side header, USB port at top).
//
//  Ordering convention for every stepper:
//    IN1 → IN2 → IN3 → IN4   (IN4 = physically closest to 3V3 / GND / GPIO15)
//
//  Parking-spot stepper gets priority for the pins nearest 3V3/GND/GPIO15.
//
//  ┌──────────────────────────────────────────────────────────────┐
//  │  GPIO15-side header (right, bottom → up):                    │
//  │    GND, 15, 2, 4, 16, 17, 5, 18, 19, GND, 21, 22, 23       │
//  │  3V3 -side header (left,  bottom → up):                      │
//  │    13, GND, 14, 27, 26, 25, 33, 32                          │
//  │  Free / avoided: 0 (boot), 12 (MTDI strap)                   │
//  └──────────────────────────────────────────────────────────────┘
// ============================================================================

// ─── Stepper Motor #1 — Exit Gate Barrier (28BYJ-48 + ULN2003) ──────────────
// IN4 (GPIO13) nearest left-side GND; remaining pins step upward.
#define STEPPER1_IN1  26
#define STEPPER1_IN2  27
#define STEPPER1_IN3  14
#define STEPPER1_IN4  13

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
// Both pins on GPIO15-side header, upper row.
#define HCSR04_1_TRIG  22
#define HCSR04_1_ECHO  21

// ─── Stepper Motor #2 — Parking Spot #2 Lift (28BYJ-48 + ULN2003) ───────────
// ★ Prime pins — nearest to 3V3 / GND / GPIO15 on the right header.
// IN4 (GPIO15) sits right next to the bottom GND pin.
#define STEPPER2_IN1  16
#define STEPPER2_IN2  4
#define STEPPER2_IN3  2
#define STEPPER2_IN4  15

// ─── HC-SR04 #2 — Parking Spot #2 Sensor ────────────────────────────────────
#define HCSR04_2_TRIG  23
#define HCSR04_2_ECHO  25

// ─── Parking / Charging Pad ──────────────────────────────────────────────────
// Distance threshold to detect a car in the charging spot (cm).
#define PARK_TRIGGER_CM      10.0f

// 28BYJ-48 half-step: 4096 steps/rev → 2048 steps = 180° (pad full travel).
#define PAD_STEPS_TRAVEL      7250
