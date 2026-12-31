#include "displayLCDXXXX.h"

bool displayLCDXXXX::isSpi2Par() {
    return false;
}

char* displayLCDXXXX::getModel() {
    return strdup("LCDXXXX");
}

void displayLCDXXXX::init() {
    begin();

    write4bits(0x03 << 4);
    utils::uSleep(4500);
    write4bits(0x03 << 4);
    utils::uSleep(4500);
    write4bits(0x03 << 4);
    utils::uSleep(4500);
    write4bits(0x02 << 4);
    command(0x20 | 0x08);
    command(0x08 | 0x04);
    command(0x01);
    utils::uSleep(2000);
    command(0x04 | 0x02);
    command(0x02);
    utils::uSleep(2000);
}

void displayLCDXXXX::printMessage(const char* message) {
    for (int i = 0; i < (int)strlen(message); ++i) {
        writeChar(message[i]);
    }
}

void displayLCDXXXX::setCursorPosition(uint8_t row, uint8_t col) {
    int row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    uint8_t cursor = 0x80 | (col + row_offsets[row]);
    command(cursor);
}

void displayLCDXXXX::getSupport(bool& lcdInfo, bool& backlight, bool& contrast) {
    lcdInfo = false;
    backlight = false;
    contrast = false;
}

void displayLCDXXXX::setBacklight(uint8_t backlight) {
}

void displayLCDXXXX::setContrast(uint8_t contrast) {
}

uint8_t displayLCDXXXX::getI2cAddressCount() {
    return backpackAddressCount();
}

uint8_t displayLCDXXXX::getI2cAddress(uint8_t index) {
    return backpackAddress(index);
}

// Private

void displayLCDXXXX::pulseEnable(uint8_t value) {
    uint8_t En = 0x04;

    expanderWrite(value | En);
    utils::uSleep(1);

    expanderWrite(value & ~En);
    utils::uSleep(50);
}

void displayLCDXXXX::write4bits(uint8_t value) {
    expanderWrite(value);
    pulseEnable(value);
}

void displayLCDXXXX::send(uint8_t value, uint8_t mode) {
    uint8_t highnib = value & 0xf0;
    uint8_t lownib = (value << 4) & 0xf0;
    write4bits((highnib) | mode);
    write4bits((lownib) | mode);
}

void displayLCDXXXX::command(uint8_t value) {
    send(value, 0);
}

void displayLCDXXXX::writeChar(uint8_t value) {
    send(value, 1);
}
