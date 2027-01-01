#pragma once

#include "modchipCommon.h"

#ifndef TOOLS
#include "settingsManager.h"
#endif

// Flash access shared by the chips with a memory mapped, unscrambled flash
class modchipFlash : public modchipCommon {
  public:
    utils::dataContainer* readBank(uint8_t bank, bool is_backup = false);
    void eraseBank(uint8_t bank, bool isUpdate);
    void writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate);
    bool verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate);

#ifndef TOOLS
    void loadSettings(settingsState& settings);
    void saveSettings(settingsState& settings);
#endif

  protected:
    virtual uint8_t bootloaderBank() = 0;
    virtual uint32_t eraseStep() { return 4096; } // smallest sector
    virtual bool writable() { return true; }
    virtual bool programByte(volatile uint8_t* lpcMemMap, uint32_t i, uint8_t value); // false = timed out
    virtual void resetFlash(volatile uint8_t* lpcMemMap) { lpcMemMap[0] = 0xF0; }
#ifndef TOOLS
    virtual uint8_t settingsBank() = 0;
    virtual uint32_t settingsOffset() = 0;
#endif
    void restoreLedColor();
};
