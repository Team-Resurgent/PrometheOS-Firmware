#include "modchipXecuter.h"
#include "flashWait.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"

// #define DISPLAY_E         0x04        //Mapped for LPCMod output format.
// #define DISPLAY_RS        0x02        //Mapped for LPCMod output format.
// #define DISP_CLEAR          0x01 // cmd: clear display command
// #define DISP_HOME           0x02 // cmd: return cursor to home
// #define DISP_ENTRY_MODE_SET 0x04 // cmd: enable cursor moving direction and enable the shift of entire display
// #define DISP_S_FLAG         0x01
// #define DISP_ID_FLAG        0x02
// #define DISP_CONTROL        0x08  //cmd: display ON/OFF
// #define DISP_D_FLAG         0x04  // display on
// #define DISP_C_FLAG         0x02  // cursor on
// #define DISP_B_FLAG         0x01  // blinking on
// #define DISP_EXT_CONTROL    0x08
//
// #define DISP_FW_FLAG        0x04
// #define DISP_BW_FLAG        0x02
// #define DISP_NW_FLAG        0x01
//
// #define DISP_SHIFT          0x10
// #define DISP_SC_FLAG        0x08
// #define DISP_RL_FLAG        0x04
// #define DISP_FUNCTION_SET   0x20
// #define DISP_DL_FLAG        0x10
// #define DISP_N_FLAG         0x08
// #define DISP_F_FLAG         0x04
// #define DISP_RE_FLAG        0x04
// #define DISP_CGRAM_SET      0x40
// #define DISP_SEGRAM_SET     0x40
#define DISP_DDRAM_SET 0x80

// Bank_Bootloader  =  0  0x000000 - 0x03ffff  Sector Size 65536  Total  262144
// Bank_PrometheOS1 =  1  0x040000 - 0x07ffff  Sector Size 65536  Total  262144
// Bank_PrometheOS2 =  2  0x080000 - 0x0bffff  Sector Size 65536  Total  262144
// Bank_PrometheOS3 =  3  0x0c0000 - 0x0fffff  Sector Size 65536  Total  262144
// Bank1_256k       =  4  0x100000 - 0x13ffff  Sector Size 65536  Total  262144
// Bank2_256k       =  5  0x140000 - 0x17ffff  Sector Size 65536  Total  262144
// Bank3_256k       =  6  0x180000 - 0x1bffff  Sector Size 65536  Total  262144
// Bank4_256k       =  7  0x1c0000 - 0x1fffff  Sector Size 65536  Total  262144
// Bank1_512k       =  7  0x100000 - 0x17ffff  Sector Size 65536  Total  524288
// Bank2_512k       =  8  0x180000 - 0x1fffff  Sector Size 65536  Total  524288
// Bank1_1024k      =  9  0x100000 - 0x1fffff  Sector Size 65536  Total 1048576

// 0x0c0000 - 0x0dffff  Total 131072 PrometheOS Continued
// 0x0e0000 - 0x0effff  Total 65536  Installer Logo
// 0x0f0000 - 0x0fffff  Total 65536  Settings

modchipXecuter::modchipXecuter() {
    mBank = XECUTER_BANK_BOOTLOADER;
}

void modchipXecuter::setLedColor(uint8_t ledColor) {
}

char* modchipXecuter::getName() {
    return strdup("Xecuter 3");
}

uint32_t modchipXecuter::getSlotCount() {
    return 4;
}

uint32_t modchipXecuter::getFlashSize(bool recovery) {
    return recovery ? (256 * 1024) : (2 * 1024 * 1024);
}

void modchipXecuter::disableRecovery() {
    outputByte(XECUTER_REGISTER_HARDWARE_BANKING, XECUTER_DISABLE_BACKUP);
}

bool modchipXecuter::isValidBankSize(uint32_t size) {
    return size == (256 * 1024) || size == (512 * 1024) || size == (1024 * 1024);
}

bool modchipXecuter::isValidFlashSize(bool recovery, uint32_t size) {
    return size == getFlashSize(recovery);
}

uint32_t modchipXecuter::getBankSize(uint8_t bank) {
    if (bank == XECUTER_BANK_BOOTLOADER) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_PROMETHEOS1) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_PROMETHEOS2) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_PROMETHEOS3) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT1_256K) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT2_256K) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT3_256K) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT4_256K) {
        return 256 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT1_512K) {
        return 512 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT2_512K) {
        return 512 * 1024;
    }
    if (bank == XECUTER_BANK_SLOT1_1024K) {
        return 1024 * 1024;
    }
    if (bank == XECUTER_BANK_BACKUP_256K) {
        return 256 * 1024;
    }
    return 0;
}

uint32_t modchipXecuter::getBankMemOffset(uint8_t bank) {
    if (bank == XECUTER_BANK_BOOTLOADER) {
        return 0x000000;
    }
    if (bank == XECUTER_BANK_PROMETHEOS1) {
        return 0x040000;
    }
    if (bank == XECUTER_BANK_PROMETHEOS2) {
        return 0x080000;
    }
    if (bank == XECUTER_BANK_PROMETHEOS3) {
        return 0x0c0000;
    }
    if (bank == XECUTER_BANK_SLOT1_256K) {
        return 0x100000;
    }
    if (bank == XECUTER_BANK_SLOT2_256K) {
        return 0x140000;
    }
    if (bank == XECUTER_BANK_SLOT3_256K) {
        return 0x180000;
    }
    if (bank == XECUTER_BANK_SLOT4_256K) {
        return 0x1c0000;
    }
    if (bank == XECUTER_BANK_SLOT1_512K) {
        return 0x100000;
    }
    if (bank == XECUTER_BANK_SLOT2_512K) {
        return 0x180000;
    }
    if (bank == XECUTER_BANK_SLOT1_1024K) {
        return 0x100000;
    }
    if (bank == XECUTER_BANK_BACKUP_256K) {
        return 0x000000;
    }
    return 0;
}

uint32_t modchipXecuter::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipXecuter::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    if (id == 0 && slots == 1) {
        return XECUTER_BANK_SLOT1_256K;
    }
    if (id == 1 && slots == 1) {
        return XECUTER_BANK_SLOT2_256K;
    }
    if (id == 2 && slots == 1) {
        return XECUTER_BANK_SLOT3_256K;
    }
    if (id == 3 && slots == 1) {
        return XECUTER_BANK_SLOT4_256K;
    }
    if (id == 0 && slots == 2) {
        return XECUTER_BANK_SLOT1_512K;
    }
    if (id == 2 && slots == 2) {
        return XECUTER_BANK_SLOT2_512K;
    }
    if (id == 0 && slots == 4) {
        return XECUTER_BANK_SLOT1_1024K;
    }
    return 0;
}

uint8_t modchipXecuter::getFlashBankCount(bool recovery) {
    return recovery ? 1 : 8;
}

uint8_t modchipXecuter::getFlashBank(bool recovery, uint8_t bank) {
    const uint8_t banks[] = {XECUTER_BANK_SLOT1_256K, XECUTER_BANK_SLOT2_256K, XECUTER_BANK_SLOT3_256K,
        XECUTER_BANK_SLOT4_256K, XECUTER_BANK_BOOTLOADER, XECUTER_BANK_PROMETHEOS1, XECUTER_BANK_PROMETHEOS2,
        XECUTER_BANK_PROMETHEOS3};
    return recovery ? XECUTER_BANK_BACKUP_256K : banks[bank];
}

uint8_t modchipXecuter::getRecoveryFlashManufacturerId() {
    setBank(XECUTER_BANK_BACKUP_256K);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0x90;

    uint8_t manuf = lpcMemMap[0] == 0x7f ? lpcMemMap[0x100] : lpcMemMap[0];
    //uint8_t devid = lpcMemMap[1] == 0x7f ? lpcMemMap[0x101] : lpcMemMap[1];

    lpcMemMap[0] = 0xF0;

    disableRecovery();
    setBank(XECUTER_BANK_BOOTLOADER);
    return manuf;
}

uint8_t modchipXecuter::getRecoveryFlashDeviceId() {
    setBank(XECUTER_BANK_BACKUP_256K);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0x90;

    //uint8_t manuf = lpcMemMap[0] == 0x7f ? lpcMemMap[0x100] : lpcMemMap[0];
    uint8_t devid = lpcMemMap[1] == 0x7f ? lpcMemMap[0x101] : lpcMemMap[1];

    lpcMemMap[0] = 0xF0;

    disableRecovery();
    setBank(XECUTER_BANK_BOOTLOADER);
    return devid;
}

void modchipXecuter::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(bank);
    setLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipXecuter::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(XECUTER_BANK_TSOP);
    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipXecuter::launchRecovery(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(XECUTER_BANK_BACKUP_256K);
    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

namespace {

const displayVariant kLcdModels1[] = {displayVariantHD44780Xecuter};
const displayVariant kLcdModels2[] = {displayVariantHD44780LPC, displayVariantLCDXXXXLPC};
const lcdModeDef kLcdModes[] = {
    {"Xecuter", 1, kLcdModels1},
    {"SMBUS", 2, kLcdModels2},
};
const lcdConfig kLcdConfig = {false, true, true, 3, kLcdModes};

} // namespace

const lcdConfig& modchipXecuter::getLcdConfig() {
    return kLcdConfig;
}

// Private

void modchipXecuter::setBank(uint8_t bank) {
    mBank = bank;

    if (mBank > 0xf) {
        outputByte(XECUTER_REGISTER_HARDWARE_BANKING, mBank);
    } else {
        outputByte(XECUTER_REGISTER_SOFTWARE_BANKING, mBank | 0x80);
    }
}

uint8_t modchipXecuter::getBank() {
    return mBank;
}

bool modchipXecuter::isEraseMemOffset(uint32_t memOffset) {
    if (mBank == XECUTER_BANK_BACKUP_256K) {
        // Handle bottom and top variants
        if (memOffset >= 0x010000 && memOffset <= 0x02ffff) {
            return (memOffset % 65536) == 0;
        }
        return (memOffset % 8192) == 0;
    }
    return (memOffset % 65536) == 0;
}

bool modchipXecuter::isProtectedMemOffset(uint32_t memOffset) {
    return false;
}

bool modchipXecuter::isSettingsMemOffset(uint32_t memOffset) {
    if (memOffset >= 0xf0000 && memOffset <= 0xfffff) {
        return true;
    }
    return false;
}

uint8_t modchipXecuter::bootloaderBank() {
    return XECUTER_BANK_BOOTLOADER;
}

#ifndef TOOLS

uint8_t modchipXecuter::settingsBank() {
    return XECUTER_SETTINGS_BANK;
}

uint32_t modchipXecuter::settingsOffset() {
    return XECUTER_SETTINGS_OFFSET;
}

#endif

bool modchipXecuter::sectorErase(uint32_t offset) {
    if (mBank != XECUTER_BANK_BACKUP_256K && (checkWriteProtect() || isProtectedMemOffset(offset))) {
        return true;
    }
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0x80;
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[offset] = 0x30;
    const bool done = flashWait::erased(&lpcMemMap[0]);
    lpcMemMap[0] = 0xF0;
    return done;
}

// The backup chip has mixed sector sizes
bool modchipXecuter::canSkipSectors(uint8_t bank) {
    return bank != XECUTER_BANK_BACKUP_256K;
}

bool modchipXecuter::checkWriteProtect() {
    if (mBank == XECUTER_BANK_BACKUP_256K) {
        return false;
    }

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0x90;
    uint8_t manuf = lpcMemMap[0];
    uint8_t devid = lpcMemMap[1];
    lpcMemMap[0] = 0xF0;

    bool isProtectOn = (devid != 0xad && devid != 0x92);
    return isProtectOn;
}
