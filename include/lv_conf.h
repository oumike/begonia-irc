/*
 * begonia-irc LVGL configuration.
 *
 * We only override what we care about here; every other option falls back to
 * LVGL's built-in defaults (lv_conf_internal.h guards each with #ifndef).
 * Found by LVGL because platformio.ini sets -DLV_CONF_INCLUDE_SIMPLE and
 * PlatformIO adds this include/ directory to the compiler search path.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/* 16-bit color. LovyanGFX's writePixels(rgb565_t*) expects NO byte swap. */
#define LV_COLOR_DEPTH   16
#define LV_COLOR_16_SWAP 0

/* Route LVGL's heap to PSRAM (the T-Deck has 8MB) so multiple channel buffers
 * have plenty of room. If PSRAM ever misbehaves, revert to the internal heap:
 *   #define LV_MEM_CUSTOM 0
 *   #define LV_MEM_SIZE   (64U * 1024U)
 */
#define LV_MEM_CUSTOM         1
#define LV_MEM_CUSTOM_INCLUDE "esp32-hal-psram.h"
#define LV_MEM_CUSTOM_ALLOC   ps_malloc
#define LV_MEM_CUSTOM_REALLOC ps_realloc
#define LV_MEM_CUSTOM_FREE    free

/* Drive LVGL's tick straight from Arduino millis() — no extra timer needed. */
#define LV_TICK_CUSTOM              1
#define LV_TICK_CUSTOM_INCLUDE      "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

/* Fonts: 12 for chrome, 16 for the header clock. The chat body is user-
 * selectable across 10/12/14/18 (Small/Medium/Large/X-Large). */
#define LV_FONT_MONTSERRAT_10 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_18 1
#define LV_FONT_DEFAULT       &lv_font_montserrat_14

/* Quieter build. */
#define LV_USE_LOG 0

#endif /* LV_CONF_H */
