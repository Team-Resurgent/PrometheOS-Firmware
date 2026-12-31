#include "displayHD44780Aladdin.h"

static displayDriver* mInstance = NULL;

displayDriver* displayHD44780Aladdin::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displayHD44780Aladdin();
    }
    return mInstance;
}

void displayHD44780Aladdin::initTail() {
    utils::ioOutputByte(ALADDIN_REGISTER_LCD_BL, (int)(settingsManager::getLcdBacklight(true) * 1.27f));
    utils::ioOutputByte(ALADDIN_REGISTER_LCD_CT, (int)(settingsManager::getLcdContrast(true) * 0.63f));
    Sleep(ALADDIN_LCD_DELAY);
}

void displayHD44780Aladdin::getSupport(bool& lcdInfo, bool& backlight, bool& contrast) {
    lcdInfo = false;
    backlight = true;
    contrast = true;
}

void displayHD44780Aladdin::setBacklight(uint8_t backlight) {
    utils::ioOutputByte(ALADDIN_REGISTER_LCD_BL, (int)(backlight * 1.27f));
    Sleep(ALADDIN_LCD_DELAY);
}

void displayHD44780Aladdin::setContrast(uint8_t contrast) {
    utils::ioOutputByte(ALADDIN_REGISTER_LCD_CT, (int)(contrast * 0.63f));
    Sleep(ALADDIN_LCD_DELAY);
}
