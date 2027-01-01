#pragma once

#include "modchipFlash.h"
#include "xboxinternals.h"

#ifndef TOOLS
#include "settingsManager.h"
#endif

class modchipXchanger : public modchipFlash {
  public:
    modchipXchanger();
    void setLedColor(uint8_t ledColor);

    char* getName();
    uint32_t getSlotCount();
    uint32_t getFlashSize(bool recovery);
    void disableRecovery();
    bool isValidBankSize(uint32_t size);
    bool isValidFlashSize(bool recovery, uint32_t size);
    uint32_t getBankSize(uint8_t bank);
    uint32_t getBankMemOffset(uint8_t bank);
    uint32_t getBankStartOffset(uint8_t bank);
    uint8_t getBankFromIdAndSlots(uint8_t id, uint8_t slots);

    uint8_t getFlashBankCount(bool recovery);
    uint8_t getFlashBank(bool recovery, uint8_t bank);

    uint8_t getRecoveryFlashManufacturerId();
    uint8_t getRecoveryFlashDeviceId();

    void launchBank(uint8_t bank, uint8_t ledColor, bool safeMode);
    void launchTsop(bool safeMode);
    void launchRecovery(bool safeMode);

  protected:
    uint8_t bootloaderBank();
#ifndef TOOLS
    uint8_t settingsBank();
    uint32_t settingsOffset();
#endif
    const lcdConfig& getLcdConfig();
    uint8_t userBankCount() {
        return 1;
    }

  private:
    void setBank(uint8_t bank);
    uint8_t getBank();
    bool isEraseMemOffset(uint32_t memOffset);
    bool isProtectedMemOffset(uint32_t memOffset);
    bool isSettingsMemOffset(uint32_t memOffset);
    bool sectorErase(uint32_t offset);

  private:
    uint8_t mBank;
    uint8_t mSpi;
};
