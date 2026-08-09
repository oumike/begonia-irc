#pragma once

// LovyanGFX device definition for the T-Deck's ST7789 panel.

#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "tdeck_pins.h"

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI      _bus;
    lgfx::Light_PWM    _light;
    lgfx::Touch_GT911  _touch;

public:
    LGFX() {
        {   // SPI bus
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = 40000000;
            cfg.freq_read   = 16000000;
            cfg.spi_3wire   = false;
            cfg.use_lock    = true;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            cfg.pin_sclk    = BOARD_SPI_SCK;
            cfg.pin_mosi    = BOARD_SPI_MOSI;
            cfg.pin_miso    = BOARD_SPI_MISO;
            cfg.pin_dc      = BOARD_TFT_DC;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {   // ST7789 panel (native 240x320 portrait; rotated to 320x240)
            auto cfg = _panel.config();
            cfg.pin_cs           = BOARD_TFT_CS;
            cfg.pin_rst          = BOARD_TFT_RST;
            cfg.pin_busy         = -1;
            cfg.memory_width     = 240;
            cfg.memory_height    = 320;
            cfg.panel_width      = 240;
            cfg.panel_height     = 320;
            cfg.offset_x         = 0;
            cfg.offset_y         = 0;
            cfg.offset_rotation  = 0;
            cfg.dummy_read_pixel = 8;
            cfg.dummy_read_bits  = 1;
            cfg.readable         = false;
            cfg.invert           = true;
            cfg.rgb_order        = false;
            cfg.dlen_16bit       = false;
            cfg.bus_shared       = true;
            _panel.config(cfg);
        }
        {   // Backlight (PWM so setBrightness() works)
            auto cfg = _light.config();
            cfg.pin_bl      = BOARD_TFT_BL;
            cfg.invert      = false;
            cfg.freq        = 44100;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        {   // GT911 capacitive touch on the shared I2C bus (port 0, same pins as
            // the keyboard). Coordinates are mapped through the panel rotation.
            // NOTE: if touch axes come out swapped/inverted on hardware, adjust
            // offset_rotation (0..7) or swap the x/y ranges below.
            auto cfg = _touch.config();
            cfg.x_min           = 0;
            cfg.x_max           = 319;
            cfg.y_min           = 0;
            cfg.y_max           = 239;
            cfg.pin_int         = BOARD_TOUCH_INT;
            cfg.pin_rst         = -1;
            cfg.bus_shared      = false;   // I2C bus, not the display's SPI bus
            cfg.offset_rotation = 0;
            cfg.i2c_port        = 0;
            cfg.i2c_addr        = BOARD_TOUCH_ADDR;
            cfg.pin_sda         = BOARD_I2C_SDA;
            cfg.pin_scl         = BOARD_I2C_SCL;
            cfg.freq            = 400000;
            _touch.config(cfg);
            _panel.setTouch(&_touch);
        }
        setPanel(&_panel);
    }
};
