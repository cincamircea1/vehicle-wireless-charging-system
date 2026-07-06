#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "core/App.h"
#include "drivers/communication/WifiMqttManager.h"

// ============================================================================
//  firmware-exit — FreeRTOS Entry Point (MQTT version)
// ============================================================================

#define STACK_SENSOR   2048
#define STACK_GATE     2048
#define STACK_PAD      2048
#define STACK_MQTT     5120

#define PRIO_SENSOR    2
#define PRIO_GATE      3
#define PRIO_PAD       2
#define PRIO_MQTT      1

void setup() {
    g_app.begin();

    // Core 0: time-critical I/O
    xTaskCreatePinnedToCore(
        App::sensorTaskFn, "sensor", STACK_SENSOR, nullptr, PRIO_SENSOR, nullptr, 0);
    xTaskCreatePinnedToCore(
        App::gateTaskFn,   "gate",   STACK_GATE,   nullptr, PRIO_GATE,   nullptr, 0);
    xTaskCreatePinnedToCore(
        App::padTaskFn,    "pad",    STACK_PAD,    nullptr, PRIO_PAD,    nullptr, 0);

    // Core 1: networking (MQTT over TLS)
    xTaskCreatePinnedToCore(
        App::mqttTaskFn, "mqtt", STACK_MQTT, nullptr, PRIO_MQTT, nullptr, 1);

    Serial.println(F("[main] All tasks created. FreeRTOS scheduler running."));
    vTaskDelete(nullptr);
}

void loop() {
    vTaskDelete(nullptr);
}
