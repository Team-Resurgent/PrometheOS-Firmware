#include "displayHD44780Smartxx.h"
#include "../context.h"

static displayDriver* mInstance = NULL;
static uint8_t mSysConVer = 0;
static bool mGotSysConVer = false;

static uint8_t getSysConVer()
{
    if (mGotSysConVer) {
        return mSysConVer;
    }
    mGotSysConVer = true;
    mSysConVer = utils::ioInputByte(0xf701) & 0x0f;
    return mSysConVer;
}

// The backlight register is 6-bit on the classic SmartXX and 7-bit on the OPX,
// so scale the 0-100 setting to the register's range for the fitted chip.
static uint8_t scaleBacklight(uint8_t backlight) {
    float scale = ((context::getModchipType() == modchipTypeSmartxxOpx) || (getSysConVer() == 0x08))
                      ? 1.27f
                      : 0.63f;
    return (uint8_t)(backlight * scale);
}

displayDriver* displayHD44780Smartxx::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displayHD44780Smartxx();
    }
    return mInstance;
}

void displayHD44780Smartxx::initTail() {
    utils::ioOutputByte(SMARTXX_REGISTER_LCD_BL, scaleBacklight(settingsManager::getLcdBacklight(true)));
    Sleep(SMARTXX_LCD_DELAY);
    if (getSysConVer() == 0x08) {
        uint8_t contrast = (uint8_t)(settingsManager::getLcdContrast(true) * 1.27f);
        utils::ioOutputByte(SMARTXX_REGISTER_LCD_BL, contrast | 0x80);
    }
    Sleep(SMARTXX_LCD_DELAY);
}

void displayHD44780Smartxx::getSupport(bool& lcdInfo, bool& backlight, bool& contrast) {
    lcdInfo = false;
    backlight = true;
    contrast = getSysConVer() == 0x08;
}

void displayHD44780Smartxx::setBacklight(uint8_t backlight) {
    utils::ioOutputByte(SMARTXX_REGISTER_LCD_BL, scaleBacklight(backlight));
    Sleep(SMARTXX_LCD_DELAY);
}

void displayHD44780Smartxx::setContrast(uint8_t contrast) {
    uint8_t value = (uint8_t)(contrast * 1.27f);
    utils::ioOutputByte(SMARTXX_REGISTER_LCD_BL, value | 0x80);
    Sleep(SMARTXX_LCD_DELAY);
}
