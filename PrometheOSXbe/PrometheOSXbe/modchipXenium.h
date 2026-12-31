#pragma once

#include "modchipCommon.h"
#include "xboxinternals.h"

#ifndef TOOLS
#include "settingsManager.h"
#endif

class modchipXenium : public modchipCommon {
  public:
    // flashMb is 2, 4 or 8: the 4MB OpenXenium layout has 12 slots, the 8MB one 28. See detect4mb() / detect8mb().
    modchipXenium(uint8_t flashMb);
    // 4MB layout needs both the A21 CPLD and a 4MB flash chip.
    static bool detect4mb();
    static bool detect4mbCpld();
    static bool detect4mbFlash();
    // 8MB layout needs both the A22 CPLD and a 8MB flash chip.
    static bool detect8mb();
    static bool detect8mbCpld();
    static bool detect8mbFlash();
    // CPLD slot windows (0xEF bit 6): lone 256K banks at slots 8 and 9 (0x8D / 0x8E), 512K at slots 10-11 (0x8F).
    static bool detectExtWindowsCpld();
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
    bool isValidSlot(uint8_t id, uint8_t slots);
    utils::dataContainer* readBank(uint8_t bank, bool is_backup = false);
    void eraseBank(uint8_t bank, bool isUpdate);
    void writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate);
    bool verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate);

    uint8_t getFlashBankCount(bool recovery);
    uint8_t getFlashBank(bool recovery, uint8_t bank);
    bankType getFlashBankType(bool recovery, uint8_t bank);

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
    const lcdConfig& getLcdConfig();
    void lcdLock() {
        EnterCriticalSection(&mMutex);
    }
    void lcdUnlock() {
        LeaveCriticalSection(&mMutex);
    }

  private:
    void setBank(uint8_t bank);
    void selectLower4mb(bool lower);
    uint8_t getBank();
    bool isEraseMemOffset(uint32_t memOffset);
    bool isProtectedMemOffset(uint32_t memOffset);
    bool isSettingsMemOffset(uint32_t memOffset);
    bool sectorErase(uint32_t offset);

  private:
    static bool selectBootloaderBank(uint8_t& value);

    CRITICAL_SECTION mMutex;
    bool mIs4mb; // 4MB or more: bit 7 bank codes, 64K sectors
    bool mIs8mb; // also has the lower 4MB behind A22
    uint8_t mLedColor;
    bool mHasExtWindows;
};
