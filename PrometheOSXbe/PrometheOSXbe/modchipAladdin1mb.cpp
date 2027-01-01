#include "modchipAladdin1mb.h"
#include "flashWait.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"

// #define ALADDIN1MB_INSTALLER_LOGO_BANK ALADDIN1MB_BANK_PROMETHEOS2
// #define ALADDIN1MB_INSTALLER_LOGO_OFFSET (0x1f0000 - 0x1c0000)

// Bank_PrometheOS =  0x84  0x000000 - 0x07ffff  Sector Size 4096  Total  524288 (See below)
// Bank1_256k      =  0x86  0x080000 - 0x0bffff  Sector Size 4096  Total  262144
// Bank_Bootloader =  0x87  0x0C0000 - 0x0fffff  Sector Size 4096  Total  262144

// 0x000000 - 0x07efff  Sector Size 4096  Total 520192 (PrometheOS)
// 0x07f000 - 0x07ffff  Sector Size 4096  Total 4096   (Settings)

modchipAladdin1mb::modchipAladdin1mb() {
    mBank = ALADDIN1MB_BANK_BOOTLOADER;
}

void modchipAladdin1mb::setLedColor(uint8_t ledColor) {
    // outputByte(ALADDIN1MB_REGISTER_LED, ledColor);
}

char* modchipAladdin1mb::getName() {
    return strdup("Aladdin 1MB");
}

uint32_t modchipAladdin1mb::getSlotCount() {
    return 1;
}

uint32_t modchipAladdin1mb::getFlashSize(bool recovery) {
    return recovery ? 0 : (1 * 1024 * 1024);
}

void modchipAladdin1mb::disableRecovery() {
}

bool modchipAladdin1mb::isValidBankSize(uint32_t size) {
    return size == (256 * 1024);
}

bool modchipAladdin1mb::isValidFlashSize(bool recovery, uint32_t size) {
    return size == getFlashSize(recovery);
}

uint32_t modchipAladdin1mb::getBankSize(uint8_t bank) {
    if (bank == ALADDIN1MB_BANK_BOOTLOADER) {
        return 256 * 1024;
    }
    if (bank == ALADDIN1MB_BANK_PROMETHEOS) {
        return 512 * 1024;
    }
    if (bank == ALADDIN1MB_BANK_SLOT1_256K) {
        return 256 * 1024;
    }
    return 0;
}

uint32_t modchipAladdin1mb::getBankMemOffset(uint8_t bank) {
    if (bank == ALADDIN1MB_BANK_SLOT1_256K) {
        return 0x080000;
    }
    if (bank == ALADDIN1MB_BANK_BOOTLOADER) {
        return 0x0c0000;
    }
    if (bank == ALADDIN1MB_BANK_PROMETHEOS) {
        return 0x000000;
    }
    return 0;
}

uint32_t modchipAladdin1mb::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipAladdin1mb::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    if (id == 0 && slots == 1) {
        return ALADDIN1MB_BANK_SLOT1_256K;
    }
    return 0;
}

uint8_t modchipAladdin1mb::getFlashBankCount(bool recovery) {
    return 3;
}

uint8_t modchipAladdin1mb::getFlashBank(bool recovery, uint8_t bank) {
    const uint8_t banks[] = {ALADDIN1MB_BANK_SLOT1_256K, ALADDIN1MB_BANK_BOOTLOADER, ALADDIN1MB_BANK_PROMETHEOS};
    return recovery ? 0 : banks[bank];
}

uint8_t modchipAladdin1mb::getRecoveryFlashManufacturerId() {
    return 0;
}

uint8_t modchipAladdin1mb::getRecoveryFlashDeviceId() {
    return 0;
}

void modchipAladdin1mb::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);    
    setBank(bank);
    setLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipAladdin1mb::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(ALADDIN1MB_BANK_TSOP);
    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipAladdin1mb::launchRecovery(bool safeMode) {
}

namespace {

const displayVariant kLcdModels1[] = {displayVariantHD44780Aladdin, displayVariantSPI2PARAladdin};
const displayVariant kLcdModels2[] = {displayVariantHD44780LPC, displayVariantLCDXXXXLPC};
const lcdModeDef kLcdModes[] = {
    {"Aladdin", 2, kLcdModels1},
    {"SMBUS", 2, kLcdModels2},
};
const lcdConfig kLcdConfig = {false, true, false, 3, kLcdModes};

} // namespace

const lcdConfig& modchipAladdin1mb::getLcdConfig() {
    return kLcdConfig;
}

// Private

void modchipAladdin1mb::setBank(uint8_t bank) {
    mBank = bank;
    outputByte(ALADDIN_REGISTER_BANKING, mBank);
}

uint8_t modchipAladdin1mb::getBank() {
    return mBank;
}

bool modchipAladdin1mb::isEraseMemOffset(uint32_t memOffset) {
    return (memOffset % 4096) == 0;
}

bool modchipAladdin1mb::isProtectedMemOffset(uint32_t memOffset) {
    return false;
}

bool modchipAladdin1mb::isSettingsMemOffset(uint32_t memOffset) {
    if (memOffset >= 0x7f000 && memOffset <= 0x7ffff) {
        return true;
    }
    return false;
}

uint8_t modchipAladdin1mb::bootloaderBank() {
    return ALADDIN1MB_BANK_BOOTLOADER;
}

#ifndef TOOLS

uint8_t modchipAladdin1mb::settingsBank() {
    return ALADDIN1MB_SETTINGS_BANK;
}

uint32_t modchipAladdin1mb::settingsOffset() {
    return ALADDIN1MB_SETTINGS_OFFSET;
}

#endif

bool modchipAladdin1mb::sectorErase(uint32_t offset) {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0x80;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[offset] = 0x30;
    const bool done = flashWait::erased(&lpcMemMap[0]);
    lpcMemMap[0x5555] = 0xF0;
    return done;
}
