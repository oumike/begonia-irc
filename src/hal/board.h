#pragma once

// T-Deck board bring-up: power rail, display, LVGL, and keyboard input.

namespace board {

// Powers peripherals, initializes the display + LVGL, and starts the keyboard
// I2C bus. Call once from setup(), before any LVGL/ui calls.
void begin();

// Non-blocking poll of the physical keyboard.
// Returns the pressed ASCII byte, or 0 if no key is available this call.
char keyboardRead();

}  // namespace board
