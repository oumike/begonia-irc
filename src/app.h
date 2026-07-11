#pragma once

// Application layer: owns the IRC connection, WiFi bring-up, command parsing,
// and the keyboard-driven compose flow.

namespace app {

// Connects WiFi and draws the initial status. Call after ui::begin().
void begin();

// Pumps the IRC connection. Call every loop().
void loop();

// Feed one keypress from the physical keyboard.
void onKey(char c);

}  // namespace app
