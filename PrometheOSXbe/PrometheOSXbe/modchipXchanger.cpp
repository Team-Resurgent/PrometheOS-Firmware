#include "modchipXchanger.h"
#include "flashWait.h"
#include "crc32.h"
#include "globalDefines.h"
#include "stringUtility.h"

#define XCHANGER_REGISTER_BANKING 0x1912
// #define XCHANGER_REGISTER_LED 0x00EE
#define XCHANGER_SPI_CLK_BIT 0x40
#define XCHANGER_SPI_MOSI_BIT 0x10

#define XCHANGER_BANK_TSOP 0x3
#define XCHANGER_BANK_BOOTLOADER 0x0
#define XCHANGER_BANK_SLOT1_256K 0x1
#define XCHANGER_BANK_PROMETHEOS 0x2

#define XCHANGER_SETTINGS_BANK XCHANGER_BANK_PROMETHEOS
#define XCHANGER_SETTINGS_OFFSET (0x07f000)
// #define XCHANGER_INSTALLER_LOGO_BANK XCHANGER_BANK_PROMETHEOS2
// #define XCHANGER_INSTALLER_LOGO_OFFSET (0x1f0000 - 0x1c0000)

// Bank_PrometheOS =  0x84  0x000000 - 0x07ffff  Sector Size 4096  Total  524288 (See below)
// Bank1_256k      =  0x86  0x080000 - 0x0bffff  Sector Size 4096  Total  262144
// Bank_Bootloader =  0x87  0x0C0000 - 0x0fffff  Sector Size 4096  Total  262144

// 0x000000 - 0x07efff  Sector Size 4096  Total 520192 (PrometheOS)
// 0x07f000 - 0x07ffff  Sector Size 4096  Total 4096   (Settings)

modchipXchanger::modchipXchanger() {
    mBank = XCHANGER_BANK_BOOTLOADER;
    mSpi = 0;
}

void modchipXchanger::setLedColor(uint8_t ledColor) {
    // outputByte(XCHANGER_REGISTER_LED, ledColor);
}

char* modchipXchanger::getName() {
    return strdup("X-Changer");
}

uint32_t modchipXchanger::getSlotCount() {
    return 1;
}

uint32_t modchipXchanger::getFlashSize(bool recovery) {
    return recovery ? 0 : (1 * 1024 * 1024);
}

void modchipXchanger::disableRecovery() {
}

bool modchipXchanger::isValidBankSize(uint32_t size) {
    return size == (256 * 1024);
}

bool modchipXchanger::isValidFlashSize(bool recovery, uint32_t size) {
    return size == getFlashSize(recovery);
}

uint32_t modchipXchanger::getBankSize(uint8_t bank) {
    if (bank == XCHANGER_BANK_PROMETHEOS) {
        return 512 * 1024;
    }
    if (bank == XCHANGER_BANK_SLOT1_256K) {
        return 256 * 1024;
    }
    if (bank == XCHANGER_BANK_BOOTLOADER) {
        return 256 * 1024;
    }
    return 0;
}

uint32_t modchipXchanger::getBankMemOffset(uint8_t bank) {
    if (bank == XCHANGER_BANK_PROMETHEOS) {
        return 0x000000;
    }
    if (bank == XCHANGER_BANK_SLOT1_256K) {
        return 0x080000;
    }
    if (bank == XCHANGER_BANK_BOOTLOADER) {
        return 0x0c0000;
    }
    return 0;
}

uint32_t modchipXchanger::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipXchanger::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    if (id == 0 && slots == 1) {
        return XCHANGER_BANK_SLOT1_256K;
    }
    return 0;
}

uint8_t modchipXchanger::getFlashBankCount(bool recovery) {
    return recovery ? 0 : 3;
}

uint8_t modchipXchanger::getFlashBank(bool recovery, uint8_t bank) {
    const uint8_t banks[] = {XCHANGER_BANK_SLOT1_256K, XCHANGER_BANK_BOOTLOADER, XCHANGER_BANK_PROMETHEOS};
    return recovery ? 0 : banks[bank];
}

uint8_t modchipXchanger::getRecoveryFlashManufacturerId() {
    return 0;
}

uint8_t modchipXchanger::getRecoveryFlashDeviceId() {
    return 0;
}

void modchipXchanger::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(bank);
    setLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipXchanger::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(XCHANGER_BANK_TSOP);
    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipXchanger::launchRecovery(bool safeMode) {
}

namespace {

const lcdConfig kLcdConfig = {false, false, false, 0, NULL};

} // namespace

const lcdConfig& modchipXchanger::getLcdConfig() {
    return kLcdConfig;
}

// Private

void modchipXchanger::setBank(uint8_t bank) {
    mBank = bank;
    outputByte(XCHANGER_REGISTER_BANKING, bank);
}

uint8_t modchipXchanger::getBank() {
    // mBank = inputByte(XCHANGER_REGISTER_BANKING);
    return mBank;
}

bool modchipXchanger::isEraseMemOffset(uint32_t memOffset) {
    return (memOffset % 4096) == 0;
}

bool modchipXchanger::isProtectedMemOffset(uint32_t memOffset) {
    return false;
}

bool modchipXchanger::isSettingsMemOffset(uint32_t memOffset) {
    if (memOffset >= 0x7f000 && memOffset <= 0x7ffff) {
        return true;
    }
    return false;
}

uint8_t modchipXchanger::bootloaderBank() {
    return XCHANGER_BANK_BOOTLOADER;
}

#ifndef TOOLS

uint8_t modchipXchanger::settingsBank() {
    return XCHANGER_SETTINGS_BANK;
}

uint32_t modchipXchanger::settingsOffset() {
    return XCHANGER_SETTINGS_OFFSET;
}

#endif

bool modchipXchanger::sectorErase(uint32_t offset) {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0x80;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[offset] = 0x30;
    const bool done = flashWait::erased(&lpcMemMap[0]);
    // lpcMemMap[0x5555]=0xaa;
    //   lpcMemMap[0x2aaa]=0x55;
    lpcMemMap[0x5555] = 0xF0;
    return done;
}
