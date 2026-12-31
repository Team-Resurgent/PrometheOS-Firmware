#include "displaySPI2PARModxo.h"

static displayDriver* mInstance = NULL;

displayDriver* displaySPI2PARModxo::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displaySPI2PARModxo();
    }
    return mInstance;
}

void displaySPI2PARModxo::begin() {
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, MODXO_LCD_SET_CLK);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, 10);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, MODXO_LCD_SET_SPI_MODE);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, 3);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, MODXO_LCD_SPI);
    utils::ioOutputByte(MODXO_REGISTER_LCD_COMMAND, 0);

}

void displaySPI2PARModxo::writeValue(uint8_t value) {
    utils::ioOutputByte(MODXO_REGISTER_LCD_DATA, value);
}
