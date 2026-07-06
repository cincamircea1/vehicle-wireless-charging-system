#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "core/App.h"
#include "drivers/communication/WifiMqttManager.h"

// ============================================================================
//  firmware-charge — FreeRTOS Entry Point (MQTT version, no ESP-NOW)
// ============================================================================

#define STACK_SENSOR       2048
#define STACK_CHARGE_CTRL  2048
#define STACK_DISPLAY      2560
#define STACK_TELEMETRY    5120   // MQTT + TLS + JSON needs extra stack

#define PRIO_SENSOR        3
#define PRIO_CHARGE_CTRL   3
#define PRIO_DISPLAY       1
#define PRIO_TELEMETRY     2     // MQTT subscribe needs timely processing

extern WifiMqttManager g_wifiMqtt;

void setup() {
    g_app.begin();

    // Core 0: time-critical I/O (sensor reading, MOSFET control)
    xTaskCreatePinnedToCore(
        App::sensorTaskFn,     "sensor",  STACK_SENSOR,      nullptr, PRIO_SENSOR,      nullptr, 0);
    xTaskCreatePinnedToCore(
        App::chargeCtrlTaskFn, "charge",  STACK_CHARGE_CTRL, nullptr, PRIO_CHARGE_CTRL, nullptr, 0);

    // Core 1: networking + display (MQTT telemetry handles both publish & subscribe)
    xTaskCreatePinnedToCore(
        App::displayTaskFn,   "display",  STACK_DISPLAY,  nullptr, PRIO_DISPLAY,  nullptr, 1);
    xTaskCreatePinnedToCore(
        App::telemetryTaskFn, "telemetry", STACK_TELEMETRY, nullptr, PRIO_TELEMETRY, nullptr, 1);

    Serial.println(F("[main] All tasks created. FreeRTOS scheduler running."));
    vTaskDelete(nullptr);
}

void loop() {
    vTaskDelete(nullptr);
}
