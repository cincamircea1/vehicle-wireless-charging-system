#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "core/App.h"

// ============================================================================
//  firmware-entrance — FreeRTOS Entry Point
//
//  Global instances (declared extern in App.cpp):
//    g_state   — mutex-protected shared state
//    g_espnow  — ESP-NOW communication manager
//    g_app     — hardware drivers
// ============================================================================

// ── Task stack sizes (words, not bytes) ─────────────────────────────────────
#define STACK_SENSOR   2048
#define STACK_GATE     2048
#define STACK_PAD      2048
#define STACK_ESPNOW   4096   // ESP-NOW needs more stack for WiFi callbacks

// ── Task priorities (higher number = higher priority) ────────────────────────
#define PRIO_SENSOR    2
#define PRIO_GATE      3      // gate must keep accurate step timing
#define PRIO_PAD       2
#define PRIO_ESPNOW    1

void setup() {
    // ── Init application (hardware + shared state) ────────────────────────
    g_app.begin();

    // ── Create FreeRTOS tasks pinned to cores ─────────────────────────────
    // Core 0: time-critical I/O (sensors, stepper control)
    xTaskCreatePinnedToCore(
        App::sensorTaskFn, "sensor", STACK_SENSOR, nullptr, PRIO_SENSOR, nullptr, 0);
    xTaskCreatePinnedToCore(
        App::gateTaskFn,   "gate",   STACK_GATE,   nullptr, PRIO_GATE,   nullptr, 0);
    xTaskCreatePinnedToCore(
        App::padTaskFn,    "pad",    STACK_PAD,    nullptr, PRIO_PAD,    nullptr, 0);

    // Core 1: networking (ESP-NOW uses WiFi subsystem which runs on Core 1)
    xTaskCreatePinnedToCore(
        App::espnowTaskFn, "espnow", STACK_ESPNOW, nullptr, PRIO_ESPNOW, nullptr, 1);

    Serial.println(F("[main] All tasks created. FreeRTOS scheduler running."));

    // ── Delete setup/loop task — FreeRTOS scheduler handles everything ───
    vTaskDelete(nullptr);
}

void loop() {
    // Never reached — FreeRTOS scheduler owns execution.
    vTaskDelete(nullptr);
}
