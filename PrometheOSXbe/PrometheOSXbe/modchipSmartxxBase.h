#pragma once

#include "modchipCommon.h"
#include "xboxinternals.h"

#ifndef TOOLS
#include "settingsManager.h"
#endif

// SmartXX (4MB) and SmartXX OPX (2MB) differ only in this data
struct smartxxBankDef {
    uint8_t bank;
    uint32_t memOffset;
    uint32_t size;
};

struct smartxxSlotDef { // the bank for a BIOS at slot "id" taking "slots" slots
    uint8_t id;
    uint8_t slots;
    uint8_t bank;
};

struct smartxxEraseRange { // first..last is erased in "sector" sized pieces
    uint32_t first;
    uint32_t last;
    uint32_t sector;
};

struct smartxxChipDef {
    const char* name;
    uint8_t slotCount;
    uint32_t flashSize;
    uint8_t fullFlashBank; // maps the whole flash, all flash work goes through it
    uint8_t xorBank;       // this and the bootloader bank are XORed with 0xD7 from 64KB up
    uint8_t settingsBank;
    uint32_t settingsOffset;
    const smartxxBankDef* banks;
    uint8_t bankCount;
    const smartxxSlotDef* slotBanks;
    uint8_t slotBankCount;
    const uint8_t* flashBanks; // walked by full flash backup / restore
    uint8_t flashBankCount;
    const smartxxEraseRange* eraseRanges;
    uint8_t eraseRangeCount;
};

class modchipSmartxxBase : public modchipCommon {
  public:
    modchipSmartxxBase(const smartxxChipDef& def);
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
    utils::dataContainer* readBank(uint8_t bank, bool is_backup = false);
    void eraseBank(uint8_t bank, bool isUpdate);
    void writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate);
    bool verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate);

    uint8_t getFlashBankCount(bool recovery);
    uint8_t getFlashBank(bool recovery, uint8_t bank);

    uint8_t getFlashManufacturerId();
    uint8_t getFlashDeviceId();
    uint8_t getRecoveryFlashManufacturerId();
    uint8_t getRecoveryFlashDeviceId();

    void launchBank(uint8_t bank, uint8_t ledColor, bool safeMode);
    void launchTsop(bool safeMode);
    void launchRecovery(bool safeMode);

#ifndef TOOLS
    void loadSettings(settingsState& settings);
    void saveSettings(settingsState& settings);
#endif

  protected:
    uint8_t userBankCount() {
        return mDef.slotCount;
    }
    bool readFlashAsBackup() {
        return true;
    }

  private:
    void setBank(uint8_t bank);
    const smartxxBankDef* findBank(uint8_t bank) const;
    bool isXorBank(uint8_t bank) const;
    uint8_t getBank();
    bool isEraseMemOffset(uint32_t memOffset);
    bool isProtectedMemOffset(uint32_t memOffset);
    bool isSettingsMemOffset(uint32_t memOffset);
    bool sectorErase(uint32_t offset);

  private:
    const smartxxChipDef& mDef;
    uint8_t mBank;
    uint8_t mSysConVer;
    uint32_t mSequenceAddressMangled;
    uint8_t mSequenceCommandMangled;
    uint32_t mUnlockCycleAddressMangled;
    uint8_t mUnlockCycleCommandMangled;
};
