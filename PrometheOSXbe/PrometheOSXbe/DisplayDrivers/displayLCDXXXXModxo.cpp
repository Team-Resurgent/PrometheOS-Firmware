#include "displayLCDXXXXModxo.h"

static displayDriver* mInstance = NULL;

displayDriver* displayLCDXXXXModxo::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displayLCDXXXXModxo();
    }
    return mInstance;
}

void displayLCDXXXXModxo::begin() {
    uint8_t address = getI2cAddress(getAddressValue());
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, MODXO_LCD_SET_CLK);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, 100);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, MODXO_LCD_REMOVE_I2C_PREFIX);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, MODXO_LCD_I2C);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, address);
    utils::uSleep(2000);
}

void displayLCDXXXXModxo::expanderWrite(uint8_t value) {
    uint8_t bl = 0x08;
    uint8_t data = (uint8_t)(value | bl);
    utils::ioOutputByte(MODXO_REGISTER_LCD_DATA, data);
}
