#include "modchipCommon.h"
#include "globalDefines.h"
#include "settingsManager.h"
#include "stringUtility.h"

utils::dataContainer* modchipCommon::readFlash(bool recovery) {
    utils::dataContainer* result = new utils::dataContainer(getFlashSize(recovery));
    uint8_t count = getFlashBankCount(recovery);
    for (uint8_t i = 0; i < count; i++) {
        uint8_t bank = getFlashBank(recovery, i);
        uint32_t memOffset = getBankMemOffset(bank);
        utils::dataContainer* bankData = readBank(bank, readFlashAsBackup());
        memcpy(result->data + memOffset, bankData->data, bankData->size);
        delete (bankData);
    }
    return result;
}

bankType modchipCommon::getFlashBankType(bool recovery, uint8_t bank) {
    return recovery || bank < userBankCount() ? bankTypeUser : bankTypeSystem;
}

uint8_t modchipCommon::getFlashManufacturerId() {
    uint8_t manuf = 0;
    uint8_t devid = 0;
    utils::readAmdFlashIds((volatile uint8_t*)LPC_MEMORY_BASE, manuf, devid);
    return manuf;
}

uint8_t modchipCommon::getFlashDeviceId() {
    uint8_t manuf = 0;
    uint8_t devid = 0;
    utils::readAmdFlashIds((volatile uint8_t*)LPC_MEMORY_BASE, manuf, devid);
    return devid;
}

displayDriver* modchipCommon::getDisplayDriver(bool current) {
    const lcdConfig& config = getLcdConfig();
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    uint8_t lcdModel = settingsManager::getLcdModel(current);
    if (lcdMode >= 1 && lcdMode < config.modeCount && lcdModel < config.modes[lcdMode - 1].modelCount) {
        return displayFactory::getDisplay(config.modes[lcdMode - 1].models[lcdModel]);
    }
    return NULL;
}

supportInfo modchipCommon::getSupportInfo(bool current) {
    const lcdConfig& config = getLcdConfig();
    supportInfo info;
    info.supportsLed = config.supportsLed;
    info.supportsLcd = config.supportsLcd;

    bool lcdInfo = false;
    bool backlight = false;
    bool contrast = false;
    displayDriver* driver = getDisplayDriver(current);
    if (driver != NULL) {
        driver->getSupport(lcdInfo, backlight, contrast);
    }
    info.supportsLcdInfo = lcdInfo;
    info.supportsLcdBacklight = backlight;
    info.supportsLcdContrast = contrast;

    info.supportsRecovery = config.supportsRecovery;
    return info;
}

uint8_t modchipCommon::getLcdModeCount() {
    return getLcdConfig().modeCount;
}

char* modchipCommon::getLcdModeString(uint8_t lcdMode) {
    const lcdConfig& config = getLcdConfig();
    if (config.modeCount == 0) {
        return strdup("");
    }
    if (lcdMode >= 1 && lcdMode < config.modeCount) {
        return strdup(config.modes[lcdMode - 1].name);
    }
    return strdup("Disabled");
}

uint8_t modchipCommon::getLcdModelCount(bool current) {
    const lcdConfig& config = getLcdConfig();
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    if (lcdMode >= 1 && lcdMode < config.modeCount) {
        return config.modes[lcdMode - 1].modelCount;
    }
    return 0;
}

char* modchipCommon::getLcdModelString(bool current, uint8_t lcdModel) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return strdup("");
    }
    return driver->getModel();
}

uint8_t modchipCommon::getLcdAddressCount(bool current) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return 0;
    }
    return driver->getI2cAddressCount();
}

char* modchipCommon::getLcdAddressString(bool current, uint8_t lcdAddress) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return strdup("");
    }
    uint8_t address = driver->getI2cAddress(lcdAddress);
    char* result = stringUtility::formatString("0x%2X", address);
    return result;
}

void modchipCommon::lcdSetCursorPosition(uint8_t row, uint8_t col) {
    if (row > 3) {
        row = 3;
    }
    if (col > 19) {
        col = 19;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    lcdLock();
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setCursorPosition(row, col);
    lcdUnlock();
}

void modchipCommon::lcdInit() {
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    lcdLock();
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->init();
    lcdUnlock();
}

void modchipCommon::lcdPrintMessage(const char* message) {
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    lcdLock();
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->printMessage(message);
    lcdUnlock();
}

void modchipCommon::lcdSetBacklight(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    lcdLock();
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setBacklight(value);
    lcdUnlock();
}

void modchipCommon::lcdSetContrast(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    lcdLock();
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setContrast(value);
    lcdUnlock();
}
