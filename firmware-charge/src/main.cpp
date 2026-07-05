#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "core/App.h"

// ============================================================================
//  firmware-charge — FreeRTOS Entry Point
// ============================================================================

#define STACK_SENSOR       2048
#define STACK_CHARGE_CTRL  2048
#define STACK_ESPNOW       4096
#define STACK_DISPLAY      2560

#define PRIO_SENSOR        3    // sensor readings keep battery data fresh
#define PRIO_CHARGE_CTRL   3    // charge control must react promptly
#define PRIO_ESPNOW        2    // networking
#define PRIO_DISPLAY       1    // lowest — serial printing is slow

void setup() {
    g_app.begin();

    // Core 0: time-critical I/O (sensor reading, MOSFET control)
    xTaskCreatePinnedToCore(
        App::sensorTaskFn,     "sensor",  STACK_SENSOR,      nullptr, PRIO_SENSOR,      nullptr, 0);
    xTaskCreatePinnedToCore(
        App::chargeCtrlTaskFn, "charge",  STACK_CHARGE_CTRL, nullptr, PRIO_CHARGE_CTRL, nullptr, 0);

    // Core 1: networking + display
    xTaskCreatePinnedToCore(
        App::espnowTaskFn,    "espnow",   STACK_ESPNOW,  nullptr, PRIO_ESPNOW,  nullptr, 1);
    xTaskCreatePinnedToCore(
        App::displayTaskFn,   "display",  STACK_DISPLAY, nullptr, PRIO_DISPLAY, nullptr, 1);

    Serial.println(F("[main] All tasks created. FreeRTOS scheduler running."));
    vTaskDelete(nullptr);
}

void loop() {
    vTaskDelete(nullptr);
}
