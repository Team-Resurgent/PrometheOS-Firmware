#include "modchipAladdin2mb.h"
#include "flashWait.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"

// #define READ_ARRAY_CMD      0xff
// #define RD_STATUS_CMD       0x70
// #define CLR_STATUS_CMD      0x50
// #define ERASE_SET_CMD       0x20
// #define ERASE_CNF_CMD       0xd0
// #define PRG_SETUP_CMD       0x40
// #define SECTOR_ERASE_SET_CMD        0x30
// #define WSM_BUSY                    0x80

// #define ALADDIN2MB_INSTALLER_LOGO_BANK ALADDIN2MB_BANK_PROMETHEOS2
// #define ALADDIN2MB_INSTALLER_LOGO_OFFSET (0x1f0000 - 0x1c0000)

// Bank_PrometheOS =  0x84  0x000000 - 0x07ffff  Sector Size 4096  Total  524288 (See below)
// Bank1_256k      =  0x86  0x080000 - 0x0bffff  Sector Size 4096  Total  262144
// Bank_Bootloader =  0x87  0x0C0000 - 0x0fffff  Sector Size 4096  Total  262144

// 0x000000 - 0x07efff  Sector Size 4096  Total 520192 (PrometheOS)
// 0x07f000 - 0x07ffff  Sector Size 4096  Total 4096   (Settings)

modchipAladdin2mb::modchipAladdin2mb() {
    mBank = ALADDIN2MB_BANK_BOOTLOADER;
}

void modchipAladdin2mb::setLedColor(uint8_t ledColor) {
    // outputByte(ALADDIN2MB_REGISTER_LED, ledColor);
}

char* modchipAladdin2mb::getName() {
    return strdup("Aladdin 2MB");
}

uint32_t modchipAladdin2mb::getSlotCount() {
    return 4;
}

uint32_t modchipAladdin2mb::getFlashSize(bool recovery) {
    return recovery ? 0 : (2 * 1024 * 1024);
}

void modchipAladdin2mb::disableRecovery() {
}

bool modchipAladdin2mb::isValidBankSize(uint32_t size) {
    return size == (256 * 1024) || size == (512 * 1024) || size == (1024 * 1024);
}

bool modchipAladdin2mb::isValidFlashSize(bool recovery, uint32_t size) {
    return size == getFlashSize(recovery);
}

uint32_t modchipAladdin2mb::getBankSize(uint8_t bank) {
    if (bank == ALADDIN2MB_BANK_SLOT1_256K) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_SLOT2_256K) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_SLOT3_256K) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_SLOT4_256K) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_SLOT1_512K) {
        return 512 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_SLOT2_512K) {
        return 512 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_SLOT1_1024K) {
        return 1024 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_BOOTLOADER) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_PROMETHEOS1) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_PROMETHEOS2) {
        return 256 * 1024;
    }
    if (bank == ALADDIN2MB_BANK_PROMETHEOS3) {
        return 256 * 1024;
    }
    return 0;
}

uint32_t modchipAladdin2mb::getBankMemOffset(uint8_t bank) {
    if (bank == ALADDIN2MB_BANK_SLOT1_256K) {
        return 0x000000;
    }
    if (bank == ALADDIN2MB_BANK_SLOT2_256K) {
        return 0x040000;
    }
    if (bank == ALADDIN2MB_BANK_SLOT3_256K) {
        return 0x080000;
    }
    if (bank == ALADDIN2MB_BANK_SLOT4_256K) {
        return 0x0c0000;
    }
    if (bank == ALADDIN2MB_BANK_SLOT1_512K) {
        return 0x000000;
    }
    if (bank == ALADDIN2MB_BANK_SLOT2_512K) {
        return 0x080000;
    }
    if (bank == ALADDIN2MB_BANK_SLOT1_1024K) {
        return 0x000000;
    }
    if (bank == ALADDIN2MB_BANK_BOOTLOADER) {
        return 0x100000;
    }
    if (bank == ALADDIN2MB_BANK_PROMETHEOS1) {
        return 0x140000;
    }
    if (bank == ALADDIN2MB_BANK_PROMETHEOS2) {
        return 0x180000;
    }
    if (bank == ALADDIN2MB_BANK_PROMETHEOS3) {
        return 0x1c0000;
    }
    return 0;
}

uint32_t modchipAladdin2mb::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipAladdin2mb::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    if (id == 0 && slots == 1) {
        return ALADDIN2MB_BANK_SLOT1_256K;
    }
    if (id == 1 && slots == 1) {
        return ALADDIN2MB_BANK_SLOT2_256K;
    }
    if (id == 2 && slots == 1) {
        return ALADDIN2MB_BANK_SLOT3_256K;
    }
    if (id == 3 && slots == 1) {
        return ALADDIN2MB_BANK_SLOT4_256K;
    }
    if (id == 0 && slots == 2) {
        return ALADDIN2MB_BANK_SLOT1_512K;
    }
    if (id == 2 && slots == 2) {
        return ALADDIN2MB_BANK_SLOT2_512K;
    }
    if (id == 0 && slots == 4) {
        return ALADDIN2MB_BANK_SLOT1_1024K;
    }
    return 0;
}

uint8_t modchipAladdin2mb::getFlashBankCount(bool recovery) {
    return 8;
}

uint8_t modchipAladdin2mb::getFlashBank(bool recovery, uint8_t bank) {
    const uint8_t banks[] = {
        ALADDIN2MB_BANK_SLOT1_256K,
        ALADDIN2MB_BANK_SLOT2_256K,
        ALADDIN2MB_BANK_SLOT3_256K,
        ALADDIN2MB_BANK_SLOT4_256K,
        ALADDIN2MB_BANK_BOOTLOADER,
        ALADDIN2MB_BANK_PROMETHEOS1,
        ALADDIN2MB_BANK_PROMETHEOS2,
        ALADDIN2MB_BANK_PROMETHEOS3,
    };
    return recovery ? 0 : banks[bank];
}

uint8_t modchipAladdin2mb::getRecoveryFlashManufacturerId() {
    return 0;
}

uint8_t modchipAladdin2mb::getRecoveryFlashDeviceId() {
    return 0;
}

void modchipAladdin2mb::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(bank);
    setLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipAladdin2mb::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(ALADDIN2MB_BANK_TSOP);
    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipAladdin2mb::launchRecovery(bool safeMode) {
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

const lcdConfig& modchipAladdin2mb::getLcdConfig() {
    return kLcdConfig;
}

// Private

void modchipAladdin2mb::setBank(uint8_t bank) {
    mBank = bank;
    outputByte(ALADDIN_REGISTER_BANKING, mBank);
}

uint8_t modchipAladdin2mb::getBank() {
    return mBank;
}

bool modchipAladdin2mb::isEraseMemOffset(uint32_t memOffset) {
    return (memOffset % 4096) == 0;
}

bool modchipAladdin2mb::isProtectedMemOffset(uint32_t memOffset) {
    return false;
}

bool modchipAladdin2mb::isSettingsMemOffset(uint32_t memOffset) {
    if (memOffset >= 0x1ff000 && memOffset <= 0x1fffff) {
        return true;
    }
    return false;
}

uint8_t modchipAladdin2mb::bootloaderBank() {
    return ALADDIN2MB_BANK_BOOTLOADER;
}

#ifndef TOOLS

uint8_t modchipAladdin2mb::settingsBank() {
    return ALADDIN2MB_SETTINGS_BANK;
}

uint32_t modchipAladdin2mb::settingsOffset() {
    return ALADDIN2MB_SETTINGS_OFFSET;
}

#endif

bool modchipAladdin2mb::programByte(volatile uint8_t* lpcMemMap, uint32_t i, uint8_t value) {
    lpcMemMap[0] = 0x50;
    lpcMemMap[0] = 0x40;
    lpcMemMap[i] = value;
    lpcMemMap[0] = 0x70;
    return flashWait::ready(lpcMemMap, flashWait::programMs);
}

bool modchipAladdin2mb::sectorErase(uint32_t offset) {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    // Unprotect mem if needed
    uint8_t originalBank = getBank();
    setBank(ALADDIN2MB_BANK_MEM_REGISTER);
    bool isProtected = lpcMemMap[0x000002] != 0;
    if (isProtected == true) {
        for (int i = 0x00; i < 0x23; i++) {
            if (i == 0x22) {
                lpcMemMap[0x1FC002] = 0x00;
            } else if (i == 0x21) {
                lpcMemMap[0x1FA002] = 0x00;
            } else if (i == 0x20) {
                lpcMemMap[0x1F8002] = 0x00;
            } else {
                lpcMemMap[(i << 16) | 0x000002] = 0x00;
            }
        }
    }
    lpcMemMap[0x400000] = 0xff;
    setBank(originalBank);

    // Erase sector
    lpcMemMap[0] = 0x50;
    lpcMemMap[0] = 0x30;
    lpcMemMap[offset] = 0xD0;
    lpcMemMap[0] = 0x70;
    const bool done = flashWait::ready(lpcMemMap, flashWait::eraseMs);
    lpcMemMap[0] = 0xff;
    return done;
}
