#include "displayHD44780Io.h"

// The Aladdin and SmartXX variants were written separately but are the same wiring: the shared code below uses the
// SMARTXX_ names, and these prove the ALADDIN_ ones are the same numbers.
#define SAME(name) static_assert((int)ALADDIN_##name == (int)SMARTXX_##name, #name " differs between Aladdin and SmartXX")
SAME(REGISTER_IO);
SAME(DISP_EN5V);
SAME(LCD_DELAY);
SAME(REGISTER_DISP_O);
SAME(DISP_FUNCTION_SET);
SAME(DISP_N_FLAG);
SAME(DISP_RE_FLAG);
SAME(DISP_CMD);
SAME(DISP_DAT);
SAME(DISP_SEGRAM_SET);
SAME(DISP_EXT_CONTROL);
SAME(DISP_NW_FLAG);
SAME(DISP_CONTROL);
SAME(DISP_D_FLAG);
SAME(DISP_CLEAR);
SAME(DISP_ENTRY_MODE_SET);
SAME(DISP_ID_FLAG);
SAME(DISP_HOME);
SAME(DISP_DDRAM_SET);
SAME(DISP_CON_E);
#undef SAME

bool displayHD44780Io::isSpi2Par() {
    return false;
}

char* displayHD44780Io::getModel() {
    return strdup("HD44780");
}

void displayHD44780Io::init() {
    utils::ioOutputByte(SMARTXX_REGISTER_IO, SMARTXX_DISP_EN5V);
    writeValue(0x33, 0);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(0x32, 0);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_FUNCTION_SET | SMARTXX_DISP_N_FLAG | SMARTXX_DISP_RE_FLAG, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_SEGRAM_SET, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_EXT_CONTROL | SMARTXX_DISP_NW_FLAG, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_FUNCTION_SET | SMARTXX_DISP_N_FLAG, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_CONTROL | SMARTXX_DISP_D_FLAG, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_CLEAR, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_ENTRY_MODE_SET | SMARTXX_DISP_ID_FLAG, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    writeValue(SMARTXX_DISP_HOME, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
    initTail();
}

void displayHD44780Io::printMessage(const char* message) {
    for (int i = 0; i < (int)strlen(message); ++i) {
        writeValue(message[i], SMARTXX_DISP_DAT);
    }
}

void displayHD44780Io::setCursorPosition(uint8_t row, uint8_t col) {
    int row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    uint8_t cursor = SMARTXX_DISP_DDRAM_SET | (col + row_offsets[row]);
    writeValue(cursor, SMARTXX_DISP_CMD);
    Sleep(SMARTXX_LCD_DELAY);
}

uint8_t displayHD44780Io::getI2cAddressCount() {
    return 0;
}

uint8_t displayHD44780Io::getI2cAddress(uint8_t index) {
    return 0;
}

// Private

void displayHD44780Io::writeValue(uint8_t value, uint8_t command) {
    uint8_t oDataHigh = (value >> 2) & 0x28;
    oDataHigh |= (value >> 0) & 0x50;
    utils::ioOutputByte(SMARTXX_REGISTER_DISP_O, command | oDataHigh);
    utils::ioOutputByte(SMARTXX_REGISTER_DISP_O, command | SMARTXX_DISP_CON_E | oDataHigh);
    utils::ioOutputByte(SMARTXX_REGISTER_DISP_O, command | oDataHigh);
    Sleep(SMARTXX_LCD_DELAY);

    uint8_t oDataLow = (value << 2) & 0x28;
    oDataLow |= (value << 4) & 0x50;
    utils::ioOutputByte(SMARTXX_REGISTER_DISP_O, command | oDataLow);
    utils::ioOutputByte(SMARTXX_REGISTER_DISP_O, command | SMARTXX_DISP_CON_E | oDataLow);
    utils::ioOutputByte(SMARTXX_REGISTER_DISP_O, command | oDataLow);
    Sleep(SMARTXX_LCD_DELAY);
}
