#include <Arduino.h>
#include <lvgl.h>

#include "hal/board.h"
#include "ui/ui.h"
#include "app.h"

void setup() {
    Serial.begin(115200);

    board::begin();  // power rail, display, LVGL, keyboard
    ui::begin();     // header / chat / footer / prompt
    app::begin();    // WiFi + IRC state
}

void loop() {
    lv_timer_handler();  // LVGL rendering + timers (clock)

    char c = board::keyboardRead();
    if (c) {
        app::onKey(c);
    }

    app::loop();  // pump IRC socket
    delay(5);
}
