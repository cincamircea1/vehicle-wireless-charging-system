#include <Arduino.h>
#include "core/App.h"

static App app;

void setup() {
    app.begin();
}

void loop() {
    app.run();
}
