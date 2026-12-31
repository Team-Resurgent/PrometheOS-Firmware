#include "displaySPI2PAR.h"

bool displaySPI2PAR::isSpi2Par() {
    return true;
}

char* displaySPI2PAR::getModel() {
    return strdup("SPI2PAR");
}

void displaySPI2PAR::init() {
    begin();

    writeValue(SPI2PAR_SHOWDISPLAY);
    utils::uSleep(2000);
    writeValue(SPI2PAR_FORMFEED);
    utils::uSleep(2000);
    writeValue(SPI2PAR_HIDECURSOR);
    utils::uSleep(2000);
    writeValue(SPI2PAR_SCROLLOFF);
    utils::uSleep(2000);
    writeValue(SPI2PAR_WRAPOFF);
    utils::uSleep(2000);
    writeValue(SPI2PAR_SETBACKLIGHT);
    writeValue(settingsManager::getLcdBacklight(true));
    utils::uSleep(2000);
    writeValue(SPI2PAR_SETCONTRAST);
    writeValue(settingsManager::getLcdContrast(true));
    utils::uSleep(2000);
}

void displaySPI2PAR::printMessage(const char* message) {
    for (int i = 0; i < (int)strlen(message); ++i) {
        writeValue(message[i]);
        utils::uSleep(2000);
    }
}

void displaySPI2PAR::setCursorPosition(uint8_t row, uint8_t col) {
    writeValue(SPI2PAR_SETCURSORPOSITION);
    writeValue(col);
    writeValue(row);
    utils::uSleep(2000);
}

void displaySPI2PAR::getSupport(bool& lcdInfo, bool& backlight, bool& contrast) {
    lcdInfo = hasLcdInfo();
    backlight = true;
    contrast = true;
}

void displaySPI2PAR::setBacklight(uint8_t backlight) {
    writeValue(SPI2PAR_SETBACKLIGHT);
    writeValue(backlight);
    utils::uSleep(2000);
}

void displaySPI2PAR::setContrast(uint8_t contrast) {
    writeValue(SPI2PAR_SETCONTRAST);
    writeValue(contrast);
    utils::uSleep(2000);
}

uint8_t displaySPI2PAR::getI2cAddressCount() {
    return 0;
}

uint8_t displaySPI2PAR::getI2cAddress(uint8_t index) {
    return 0;
}

void displaySPI2PAR::writeValueCsClk(uint8_t value, uint16_t port, uint8_t csBit, uint8_t clkBit, uint8_t mosiBit) {
    uint8_t spi = getSpiValue();

    spi |= clkBit;
    spi &= ~csBit;
    utils::ioOutputByte(port, spi);
    utils::uSleep(0x1);

    uint8_t i = 8;
    do {
        if ((value & 0x80) > 0) {
            spi |= mosiBit;
        } else {
            spi &= ~mosiBit;
        }

        spi &= ~clkBit;
        utils::ioOutputByte(port, spi);
        utils::uSleep(0x1);

        spi |= clkBit;
        utils::ioOutputByte(port, spi);
        utils::uSleep(0x1);

        value = value << 1;
        i--;
    } while (i > 0);

    spi |= csBit;
    utils::ioOutputByte(port, spi);
    utils::uSleep(0x1);

    setSpiValue(spi);
}
