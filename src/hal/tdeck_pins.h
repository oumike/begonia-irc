#pragma once

// LilyGo T-Deck (ESP32-S3) pin map — the subset begonia-irc needs.

#define BOARD_POWERON   10   // Peripheral power rail; MUST be HIGH for kbd/display
#define BOARD_I2C_SDA   18   // Shared I2C (keyboard MCU lives here)
#define BOARD_I2C_SCL   8

// Shared SPI bus (TFT / SD / radio all share it)
#define BOARD_SPI_SCK   40
#define BOARD_SPI_MOSI  41
#define BOARD_SPI_MISO  38

// ST7789 320x240 display
#define BOARD_TFT_CS    12
#define BOARD_TFT_DC    11
#define BOARD_TFT_RST   -1   // Not wired to a GPIO
#define BOARD_TFT_BL    42   // Backlight

// I2C keyboard (ESP32-C3 running its own firmware)
#define BOARD_KB_ADDR   0x55
