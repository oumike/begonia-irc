#include "board.h"

#include <Arduino.h>
#include <Wire.h>
#include <lvgl.h>

#include "lgfx_tdeck.h"
#include "tdeck_pins.h"

namespace {

LGFX gfx;

// Landscape resolution after setRotation(1).
constexpr uint16_t SCREEN_W = 320;
constexpr uint16_t SCREEN_H = 240;

// Partial draw buffer (40 lines). Lives in internal RAM: ~25KB.
constexpr uint32_t BUF_LINES = 40;
lv_color_t draw_pixels[SCREEN_W * BUF_LINES];
lv_disp_draw_buf_t draw_buf;
lv_disp_drv_t disp_drv;

lv_indev_drv_t indev_drv;  // capacitive touch -> LVGL pointer

void disp_flush(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p) {
    const uint32_t w = area->x2 - area->x1 + 1;
    const uint32_t h = area->y2 - area->y1 + 1;

    gfx.startWrite();
    gfx.setAddrWindow(area->x1, area->y1, w, h);
    gfx.writePixels(reinterpret_cast<lgfx::rgb565_t*>(&color_p->full), w * h);
    gfx.endWrite();

    lv_disp_flush_ready(drv);
}

void touch_read(lv_indev_drv_t*, lv_indev_data_t* data) {
    int32_t x = 0, y = 0;
    if (gfx.getTouch(&x, &y)) {
        data->state   = LV_INDEV_STATE_PRESSED;
        data->point.x = x;
        data->point.y = y;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

}  // namespace

namespace board {

void begin() {
    // 1. Enable the peripheral power rail (keyboard + display backlight depend
    //    on it), then give the keyboard's MCU a moment to boot.
    pinMode(BOARD_POWERON, OUTPUT);
    digitalWrite(BOARD_POWERON, HIGH);
    delay(500);

    // 2. Keyboard I2C.
    Wire.begin(BOARD_I2C_SDA, BOARD_I2C_SCL);

    // 3. Display.
    gfx.init();
    gfx.setRotation(1);        // landscape 320x240
    gfx.setBrightness(180);
    gfx.fillScreen(0x0000);

    // 4. LVGL.
    lv_init();
    lv_disp_draw_buf_init(&draw_buf, draw_pixels, nullptr, SCREEN_W * BUF_LINES);

    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res  = SCREEN_W;
    disp_drv.ver_res  = SCREEN_H;
    disp_drv.flush_cb = disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    // 5. Touch input device (tap + scroll).
    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = touch_read;
    lv_indev_drv_register(&indev_drv);
}

char keyboardRead() {
    char c = 0;
    Wire.requestFrom((uint8_t)BOARD_KB_ADDR, (uint8_t)1);
    if (Wire.available()) {
        c = Wire.read();
    }
    return c;  // T-Deck keyboard returns 0 when no key is pending
}

}  // namespace board
