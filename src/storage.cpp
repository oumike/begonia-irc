#include "storage.h"

#include <SPI.h>
#include <SD.h>

#include "hal/tdeck_pins.h"

namespace storage {

const char* CONFIG_PATH = "/begonia-config.json";

namespace {
bool g_ok = false;
}

bool begin() {
    // Keep the radio off the shared bus so it doesn't interfere with the SD.
    pinMode(BOARD_RADIO_CS, OUTPUT);
    digitalWrite(BOARD_RADIO_CS, HIGH);

    // The display (LovyanGFX, bus_shared=true) cooperates on the same pins.
    SPI.begin(BOARD_SPI_SCK, BOARD_SPI_MISO, BOARD_SPI_MOSI);
    g_ok = SD.begin(BOARD_SD_CS, SPI);
    return g_ok;
}

bool available() { return g_ok; }

bool writeText(const char* path, const String& data) {
    if (!g_ok) return false;
    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;
    f.print(data);
    f.close();
    return true;
}

bool readText(const char* path, String& out) {
    if (!g_ok) return false;
    File f = SD.open(path, FILE_READ);
    if (!f) return false;
    out = f.readString();
    f.close();
    return true;
}

}  // namespace storage
