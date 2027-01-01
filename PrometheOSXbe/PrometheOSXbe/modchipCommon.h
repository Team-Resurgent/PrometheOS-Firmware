#pragma once

#include "modchip.h"
#include "DisplayDrivers/displayFactory.h"

// LCD mode 1 is modes[0]. Mode 0 is "Disabled".
struct lcdModeDef {
    const char* name;
    uint8_t modelCount;
    const displayVariant* models;
};

struct lcdConfig {
    bool supportsLed;
    bool supportsLcd;
    bool supportsRecovery;
    uint8_t modeCount; // including "Disabled", 0 = no LCD
    const lcdModeDef* modes;
};

// Code shared by the chip drivers
class modchipCommon : public modchip {
  public:
    utils::dataContainer* readFlash(bool recovery);
    bankType getFlashBankType(bool recovery, uint8_t bank);
    uint8_t getFlashManufacturerId();
    uint8_t getFlashDeviceId();

    displayDriver* getDisplayDriver(bool current);
    supportInfo getSupportInfo(bool current);
    uint8_t getLcdModeCount();
    char* getLcdModeString(uint8_t lcdMode);
    uint8_t getLcdModelCount(bool current);
    char* getLcdModelString(bool current, uint8_t lcdModel);
    uint8_t getLcdAddressCount(bool current);
    char* getLcdAddressString(bool current, uint8_t lcdAddress);

    void lcdSetCursorPosition(uint8_t row, uint8_t col);
    void lcdInit();
    void lcdPrintMessage(const char* message);
    void lcdSetBacklight(uint8_t value);
    void lcdSetContrast(uint8_t value);

  protected:
    virtual const lcdConfig& getLcdConfig() = 0;
    // Held around LCD access, for chips whose display shares the bank register
    virtual void lcdLock() {}
    virtual void lcdUnlock() {}
    virtual uint8_t userBankCount() { return 4; } // flash banks below this are user banks
    virtual bool readFlashAsBackup() { return false; }
};
