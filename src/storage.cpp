#include "storage.h"

#include <SPI.h>
#include <SD.h>

#include "hal/tdeck_pins.h"

namespace storage {

const char* CONFIG_PATH = "/begonia/begonia-conf.json";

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

bool exists(const char* path) {
    return g_ok && SD.exists(path);
}

bool writeText(const char* path, const String& data) {
    if (!g_ok) return false;
    // Create the parent directory (e.g. /begonia) if it doesn't exist —
    // SD.open(FILE_WRITE) won't create missing directories itself.
    String p(path);
    int slash = p.lastIndexOf('/');
    if (slash > 0) {
        String dir = p.substring(0, slash);
        if (!SD.exists(dir)) SD.mkdir(dir);
    }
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
