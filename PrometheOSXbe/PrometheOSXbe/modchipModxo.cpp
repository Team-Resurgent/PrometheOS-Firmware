#include "modchipModxo.h"
#include "flashWait.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"
#include <conio.h>

//
// #define MODXO_BANK_SLOT1_256K 0x04
// #define MODXO_BANK_SLOT2_256K 0x05
// #define MODXO_BANK_SLOT3_256K 0x06
// #define MODXO_BANK_SLOT4_256K 0x07
// #define MODXO_BANK_SLOT5_256K 0x08
// #define MODXO_BANK_SLOT6_256K 0x09
// #define MODXO_BANK_SLOT7_256K 0x0a
// #define MODXO_BANK_SLOT8_256K 0x0b
// #define MODXO_BANK_SLOT9_256K 0x0c
// #define MODXO_BANK_SLOT10_256K 0x0d
// #define MODXO_BANK_SLOT11_256K 0x0e
// #define MODXO_BANK_SLOT12_256K 0x0f
//
// #define MODXO_BANK_PROM1_512K 0x40
// #define MODXO_BANK_PROM2_512K 0x41
// #define MODXO_BANK_SLOT1_512K 0x42
// #define MODXO_BANK_SLOT2_512K 0x43
// #define MODXO_BANK_SLOT3_512K 0x44
// #define MODXO_BANK_SLOT4_512K 0x45
// #define MODXO_BANK_SLOT5_512K 0x46
// #define MODXO_BANK_SLOT6_512K 0x47
//
// #define MODXO_BANK_PROM1_1024K 0x80
// #define MODXO_BANK_SLOT1_1024K 0x81
// #define MODXO_BANK_SLOT2_1024K 0x82
// #define MODXO_BANK_SLOT3_1024K 0x83
// #define MODXO_BANK_SLOT4_1024K 0x84
// #define MODXO_BANK_SLOT5_1024K 0x85
// #define MODXO_BANK_SLOT6_1024K 0x86
// #define MODXO_BANK_SLOT7_1024K 0x87
// #define MODXO_BANK_SLOT8_1024K 0x88
// #define MODXO_BANK_SLOT9_1024K 0x89
// #define MODXO_BANK_SLOT10_1024K 0x8a
// #define MODXO_BANK_SLOT11_1024K 0x8b
// #define MODXO_BANK_SLOT12_1024K 0x8c
// #define MODXO_BANK_SLOT13_1024K 0x8d
// #define MODXO_BANK_SLOT14_1024K 0x8e
// #define MODXO_BANK_SLOT15_1024K 0x8f

#define MODXO_SETTINGS_BANK MODXO_BANK_PROMETHEOS2
#define MODXO_SETTINGS_OFFSET (0x040000 - 0x1000)

// Bank Name      Bank Value        Offset    Size
//
// Tsop           1XXX XXXX         NA        NA
//
// Modxo_256k     0000 0000         0x000000  0x040000
// PromBL_256k    0000 0001         0x040000  0x040000
// PromOS1_256k   0000 0010         0x080000  0x040000
// PromOS2_256k   0000 0011         0x0c0000  0x040000
//
// Bank01_256k    0000 0100         0x100000  0x040000
// Bank02_256k    0000 0101         0x140000  0x040000
// Bank03_256k    0000 0110         0x180000  0x040000
// Bank04_256k    0000 0111         0x1c0000  0x040000
//
// Bank05_256k    0000 1000         0x200000  0x040000 (4+16mb only)
// Bank06_256k    0000 1001         0x240000  0x040000 (4+16mb only)
// Bank07_256k    0000 1010         0x280000  0x040000 (4+16mb only)
// Bank08_256k    0000 1011         0x2c0000  0x040000 (4+16mb only)
//
// Bank09_256k    0000 1100         0x300000  0x040000 (4+16mb only)
// Bank10_256k    0000 1101         0x340000  0x040000 (4+16mb only)
// Bank11_256k    0000 1110         0x380000  0x040000 (4+16mb only)
// Bank12_256k    0000 1111         0x3c0000  0x040000 (4+16mb only)
//
// Prom01_512k    0001 0000         0x000000  0x080000
// Prom02_512k    0001 0001         0x080000  0x080000
// Bank01_512k    0001 0010         0x100000  0x080000
// Bank02_512k    0001 0011         0x180000  0x080000
// Bank03_512k    0001 0100         0x200000  0x080000 (4+16mb only)
// Bank04_512k    0001 0101         0x280000  0x080000 (4+16mb only)
// Bank05_512k    0001 0110         0x300000  0x080000 (4+16mb only)
// Bank06_512k    0001 0111         0x380000  0x080000 (4+16mb only)
//
// Prom01_1024k   0010 0000         0x000000  0x100000
// Bank01_1024k   0010 0001         0x100000  0x100000
// Bank02_1024k   0010 0010         0x200000  0x100000 (4+16mb only)
// Bank03_1024k   0010 0011         0x300000  0x100000 (4+16mb only)
// Bank04_1024k   0010 0100         0x400000  0x100000 (16mb only)
// Bank05_1024k   0010 0101         0x500000  0x100000 (16mb only)
// Bank06_1024k   0010 0110         0x600000  0x100000 (16mb only)
// Bank07_1024k   0010 0111         0x700000  0x100000 (16mb only)
// Bank08_1024k   0010 1000         0x800000  0x100000 (16mb only)
// Bank09_1024k   0010 1001         0x900000  0x100000 (16mb only)
// Bank10_1024k   0010 1010         0xa00000  0x100000 (16mb only)
// Bank11_1024k   0010 1011         0xb00000  0x100000 (16mb only)
// Bank12_1024k   0010 1100         0xc00000  0x100000 (16mb only)
// Bank13_1024k   0010 1101         0xd00000  0x100000 (16mb only)
// Bank14_1024k   0010 1110         0xe00000  0x100000 (16mb only)
// Bank15_1024k   0010 1111         0xf00000  0x100000 (16mb only)

// This must match enum from:
// https://github.com/Team-Resurgent/Modxo/blob/main/src/modxo/modxo_ports.h#L36
typedef enum {
    MODXO_VARIANT_OFFICIAL_PICO,
    MODXO_VARIANT_OFFICIAL_PICO2,
    MODXO_VARIANT_RP2040_ZERO_TINY,
    MODXO_VARIANT_YD_RP2040,
    MODXO_VARIANT_XIAO_RP2040,
    MODXO_VARIANT_R3MUX,
    MODXO_VARIANT_WEACT,
} MODXO_VARIANT_TYPE;

static uint8_t getI2cAddress(bool current) {
    int lcdAddressArray[] = {0x27, 0x3C, 0x3D, 0x3F};
    return lcdAddressArray[settingsManager::getLcdAddress(current)];
}

static char* getI2cAddressString(bool current) {
    char* lcdAddressArray[] = {"0x27", "0x3C", "0x3D", "0x3F"};
    return strdup(lcdAddressArray[settingsManager::getLcdAddress(current)]);
}

modchipModxo::modchipModxo() {
    mBank = MODXO_BANK_BOOTLOADER;
}

void modchipModxo::setLedColor(uint8_t ledColor) {
    flashWait::port(MODXO_REGISTER_LED_COMMAND, false, 10);

    outputByte(MODXO_REGISTER_LED_COMMAND, MODXO_LED_CMD_SELECT_STRIP);
    outputByte(MODXO_REGISTER_LED_DATA, 0);

    outputByte(MODXO_REGISTER_LED_COMMAND, MODXO_LED_CMD_SET_PIX_COUNT);
    outputByte(MODXO_REGISTER_LED_DATA, 255); // This count is Pixel Count - 1, thus 255 is 256 pixels

    outputByte(MODXO_REGISTER_LED_COMMAND, MODXO_LED_CMD_FILL_STRIP_COL);
    outputByte(MODXO_REGISTER_LED_DATA, (ledColor & 1) == 1 ? 0xff : 0x00);
    outputByte(MODXO_REGISTER_LED_DATA, (ledColor & 2) == 2 ? 0xff : 0x00);
    outputByte(MODXO_REGISTER_LED_DATA, (ledColor & 4) == 4 ? 0xff : 0x00);

    outputByte(MODXO_REGISTER_LED_COMMAND, MODXO_LED_CMD_UPDATE_STRIPS);
}

void modchipModxo::setFixedLedColor(uint8_t ledColor) {
    flashWait::port(MODXO_REGISTER_LED_COMMAND, false, 10);

    outputByte(MODXO_REGISTER_LED_COMMAND, MODXO_LED_CMD_SELECT_COLOR);
    outputByte(MODXO_REGISTER_LED_DATA, ledColor);
}

char* modchipModxo::getName() {
    uint8_t variantId = inputByte(MODXO_REGISTER_VARIANT_ID);
    char* variantName = "";

    switch (variantId) {
        case MODXO_VARIANT_OFFICIAL_PICO:
            variantName = "Official Pico";
            break;
        case MODXO_VARIANT_OFFICIAL_PICO2:
            variantName = "Official Pico2";
            break;
        case MODXO_VARIANT_RP2040_ZERO_TINY:
            variantName = "RP2040 Zero & Tiny";
            break;
        case MODXO_VARIANT_YD_RP2040:
            variantName = "YD-RP2040";
            break;
        case MODXO_VARIANT_XIAO_RP2040:
            variantName = "XIAO-RP2040";
            break;
        case MODXO_VARIANT_R3MUX:
            variantName = "R3Mux";
            break;
        case MODXO_VARIANT_WEACT:
            variantName = "Weact";
            break;
    }

    return stringUtility::formatString("ModXo (%s)", variantName);
}

uint32_t modchipModxo::getSlotCount() {
    uint32_t size = inputByte(MODXO_REGISTER_SIZE);
    uint32_t totalSlots = 4;
    if (size >= 16) {
        totalSlots = 16;
    } else if (size >= 8) {
        totalSlots = 12;
    } else if (size >= 4) {
        totalSlots = 8;
    }
    return totalSlots;
}

uint32_t modchipModxo::getFlashSize(bool recovery) {
    uint32_t size = inputByte(MODXO_REGISTER_SIZE);
    return recovery ? 0 : (size << 20);
}

void modchipModxo::disableRecovery() {
}

bool modchipModxo::isValidBankSize(uint32_t size) {
    return size == (256 * 1024) || size == (512 * 1024) || size == (1024 * 1024);
}

bool modchipModxo::isValidFlashSize(bool recovery, uint32_t size) {
    return size == getFlashSize(recovery) || size == (1024 * 1024);
}

uint32_t modchipModxo::getBankSize(uint8_t bank) {
    // Return 0 if tsop bank
    if ((bank & 0xc0) == 0xc0) {
        return 0;
    }

    uint32_t flashSizeMb = inputByte(MODXO_REGISTER_SIZE) << 20;
    uint32_t bankSizeKb = 1 << (18 + ((bank & 0xc0) >> 6));
    uint32_t flashOffset = (bank & 0x3f) * bankSizeKb;

    // Return 0 if offset greater than flash size
    if ((flashOffset + bankSizeKb) > flashSizeMb) {
        return 0;
    }

    return bankSizeKb;
}

uint32_t modchipModxo::getBankMemOffset(uint8_t bank) {
    // Return 0 if tsop bank
    if ((bank & 0xc0) == 0xc0) {
        return 0;
    }

    uint32_t flashSizeMb = inputByte(MODXO_REGISTER_SIZE) << 20;
    uint32_t bankSizeKb = 1 << (18 + ((bank & 0xc0) >> 6));
    uint32_t flashOffset = (bank & 0x3f) * bankSizeKb;

    // Return 0 if offset greater than flash size
    if ((flashOffset + bankSizeKb) > flashSizeMb) {
        return 0;
    }

    return flashOffset;
}

uint32_t modchipModxo::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipModxo::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    uint32_t flashSizeMb = inputByte(MODXO_REGISTER_SIZE) << 20;
    uint32_t bankSizeKb = slots << 18;
    uint32_t idOffset = 4 / slots;
    uint8_t tempSlots = slots >> 1;
    uint8_t tempId = (uint8_t)((id / slots) + idOffset);
    uint32_t flashOffset = tempId * bankSizeKb;

    // Return 0 if offset greater than flash size
    if ((flashOffset + bankSizeKb) > flashSizeMb) {
        return 0;
    }

    return (tempSlots << 6) | tempId;
}

utils::dataContainer* modchipModxo::readBank(uint8_t bank, bool is_backup) {
    setBank(bank);
    uint32_t bankSize = getBankSize(bank);
    utils::dataContainer* dataContainer = new utils::dataContainer(bankSize);
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)(LPC_MEMORY_BASE + getBankStartOffset(bank));
    memcpy(dataContainer->data, (void*)&lpcMemMap[0], bankSize);
    setBank(MODXO_BANK_BOOTLOADER);
    return dataContainer;
}

void modchipModxo::eraseBank(uint8_t bank, bool isUpdate) {
    setBank(bank);

    setLedColor(LED_COLOR_AMBER);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint32_t memOffset = getBankMemOffset(bank);
    uint32_t startOffset = getBankStartOffset(bank);
    uint32_t bankSize = getBankSize(bank);

    uint32_t offset = 0;
    while (offset < bankSize) {
        uint32_t currentOffset = memOffset + startOffset + offset;
        if (!(isUpdate && isSettingsMemOffset(currentOffset)) && isEraseMemOffset(currentOffset) && !isUnchanged(offset)) {
            if (!sectorErase(offset)) {
                break;
            }
        }
        offset += 4096;
    }

    setBank(MODXO_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

void modchipModxo::writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(bank);

    setLedColor(LED_COLOR_BLUE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)(LPC_MEMORY_BASE + getBankStartOffset(bank));

    uint32_t memOffset = getBankMemOffset(bank);
    uint32_t startOffset = getBankStartOffset(bank);

    bool needsFlush = false;
    uint8_t sector = 0;
    for (uint32_t i = 0; i < dataContainer->size; i++) {
        if (isUnchanged(i)) {
            continue;
        }
        if ((isUpdate && isSettingsMemOffset(memOffset + startOffset + i)) || isProtectedMemOffset(memOffset + startOffset + i) == true) {
            continue;
        }
        needsFlush = true;
        sector = (uint8_t)(i >> 12);
        uint8_t value = (uint8_t)dataContainer->data[i];
        lpcMemMap[i] = value;
        if (needsFlush && (i & 0xfff) == 0xfff) {
            needsFlush = false;
            outputByte(MODXO_REGISTER_MEM_FLUSH, sector);
            if (!flashWait::port(MODXO_REGISTER_MEM_FLUSH, true, 2)) {
                break;
            }
        }
    }

    if (needsFlush) {
        outputByte(MODXO_REGISTER_MEM_FLUSH, sector);
        flashWait::port(MODXO_REGISTER_MEM_FLUSH, true, 2);
    }

    setBank(MODXO_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

bool modchipModxo::verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(bank);

    utils::dataContainer* writtenData = readBank(bank, false);

    setLedColor(LED_COLOR_PURPLE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint32_t memOffset = getBankMemOffset(bank);
    uint32_t startOffset = getBankStartOffset(bank);

    bool ok = true;
    for (uint32_t i = 0; i < dataContainer->size; i++) {
        if ((isUpdate && isSettingsMemOffset(memOffset + startOffset + i)) || isProtectedMemOffset(memOffset + startOffset + i) == true) {
            continue;
        }
        if (writtenData->data[i] == dataContainer->data[i]) {
            continue;
        }
        ok = false;
        break;
    }

    delete (writtenData);

    setBank(MODXO_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
    return ok;
}

uint8_t modchipModxo::getFlashBankCount(bool recovery) {
    uint8_t size = inputByte(MODXO_REGISTER_SIZE);
    return recovery ? 0 : size;
}

uint8_t modchipModxo::getFlashBank(bool recovery, uint8_t bank) {
    return recovery ? 0 : (bank | 0x80);
}

bankType modchipModxo::getFlashBankType(bool recovery, uint8_t bank) {
    return recovery ? bankTypeUser : (bank == 0 ? bankTypeSystem : bankTypeUser);
}

utils::dataContainer* modchipModxo::readFlash(bool recovery) {
    uint32_t flashsize = getFlashSize(recovery);
    utils::dataContainer* result = new utils::dataContainer(flashsize);
    uint8_t banks = getFlashBankCount(recovery);
    for (uint8_t i = 0; i < banks; i++) {
        uint8_t bank = getFlashBank(recovery, i);
        uint32_t memOffset = getBankMemOffset(bank);
        utils::dataContainer* bankData = readBank(bank, false);
        memcpy(result->data + memOffset, bankData->data, bankData->size);
        delete (bankData);
    }
    return result;
}

#define IO_LONG_REG_PORT 0x2888
#define IO_CMD_PORT 0x288C

uint8_t modchipModxo::getFlashId(uint8_t offset) {
    bool shortcut_enabled = false;
    uint8_t curr_win_id = 0;
    uint8_t *read_addr = (uint8_t*)0xff100000;
    uint8_t id = 0;

    _outp(IO_CMD_PORT, 9);
    shortcut_enabled = _inp(IO_CMD_PORT) == 1;

    _outp(IO_CMD_PORT, 1);
    curr_win_id = _inp(IO_CMD_PORT);

    if(shortcut_enabled) _outpw(IO_CMD_PORT, 0x0009); // Disable shortcut buffer

    _outpw(IO_CMD_PORT, 0x0100); // Enable lpc_mem_window feature
    _outpw(IO_CMD_PORT, 0x0001); // set window ID to 0, all the following commands affect this window
    _outpw(IO_CMD_PORT, 0x0804); // set lpc window type (0x8 = Send raw flash commands)

    _outpd(IO_LONG_REG_PORT, (uint32_t)read_addr);  // Set long register
    _outpw(IO_CMD_PORT, 0x0002); // set lpc window base addr
    _outpd(IO_LONG_REG_PORT, 256); // Set long register
    _outpw(IO_CMD_PORT, 0x0003); // set lpc window length
    _outpw(IO_CMD_PORT, 0x0305); // enable the window

    memset((void*)read_addr, 0x9f, 0x11); // set command send to flash (JEDEC ID)

    _outpw(IO_CMD_PORT, 0x0107); // set the type-specific cmd (for flash, 0x1 = send it)
    _outpw(IO_CMD_PORT, 0x1106); // run flash_do_cmd() on modxo

    id = read_addr[1+offset];

    _outpw(IO_CMD_PORT, 0x0005); // disable the window

    if(shortcut_enabled) {
        _outpw(IO_CMD_PORT, 0x0109); // Re-enable shortcut buffer
        _outp(IO_CMD_PORT, 0x01);
        _outp(IO_CMD_PORT+1, curr_win_id);
    } else {
        _outpw(IO_CMD_PORT, 0x0000); // Disable lpc_mem_window feature
    }

    return id;
}

uint8_t modchipModxo::getFlashManufacturerId() {
    return getFlashId(0);
}

uint8_t modchipModxo::getFlashDeviceId() {
    return getFlashId(2);
}

uint8_t modchipModxo::getRecoveryFlashManufacturerId() {
    return 0;
}

uint8_t modchipModxo::getRecoveryFlashDeviceId() {
    return 0;
}

void modchipModxo::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(bank);
    setFixedLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipModxo::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(MODXO_BANK_TSOP);
    setFixedLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipModxo::launchRecovery(bool safeMode) {
}

#ifndef TOOLS

void modchipModxo::loadSettings(settingsState& settings) {
    setBank(MODXO_SETTINGS_BANK);

    setLedColor(LED_COLOR_WHITE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    memcpy(&settings, (void*)&lpcMemMap[MODXO_SETTINGS_OFFSET], sizeof(settings));
    uint32_t checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), sizeof(settings) - sizeof(uint32_t));

    setBank(MODXO_BANK_BOOTLOADER);

    if (checksum != settings.checksum ||
        versioning::compareVersion(settings.version, settingsManager::getVersion()) != 0) {
        settingsManager::initSettings();
        settingsManager::saveSettings();
    }

    setLedColor(settingsManager::getLedColor());
}

void modchipModxo::saveSettings(settingsState& settings) {
    setBank(MODXO_SETTINGS_BANK);

    settings.checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), sizeof(settings) - sizeof(uint32_t));
    utils::dataContainer* settingsData = new utils::dataContainer((char*)&settings, sizeof(settings), sizeof(settings));

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    setLedColor(LED_COLOR_AMBER);
    sectorErase(MODXO_SETTINGS_OFFSET);

    setLedColor(LED_COLOR_BLUE);

    bool needsFlush = false;
    uint8_t sector = (uint8_t)(MODXO_SETTINGS_OFFSET >> 12);
    for (uint32_t i = 0; i < settingsData->size; i++) {
        needsFlush = true;
        uint8_t value = (uint8_t)settingsData->data[i];
        lpcMemMap[MODXO_SETTINGS_OFFSET + i] = value;
        if (needsFlush && ((MODXO_SETTINGS_OFFSET + i) & 0xfff) == 0xfff) {
            needsFlush = false;
            outputByte(MODXO_REGISTER_MEM_FLUSH, sector);
            if (!flashWait::port(MODXO_REGISTER_MEM_FLUSH, true, 2)) {
                break;
            }
            sector++;
        }
    }

    if (needsFlush) {
        outputByte(MODXO_REGISTER_MEM_FLUSH, sector);
        flashWait::port(MODXO_REGISTER_MEM_FLUSH, true, 2);
    }

    delete (settingsData);

    setBank(MODXO_BANK_BOOTLOADER);

    setLedColor(settingsManager::getLedColor());
}

#endif

displayDriver* modchipModxo::getDisplayDriver(bool current) {
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    uint8_t lcdModel = settingsManager::getLcdModel(current);
    if (lcdMode == 1) {
        if (lcdModel == 0) {
            return displayFactory::getDisplay(displayVariantHD44780Modxo);
        }
        if (lcdModel == 1) {
            return displayFactory::getDisplay(displayVariantLCDXXXXModxo);
        }
    }
    if (lcdMode == 2) {
        if (lcdModel == 0) {
            return displayFactory::getDisplay(displayVariantSPI2PARModxo);
        }
	}
	if (lcdMode == 3) {
        if (lcdModel == 0) {
            return displayFactory::getDisplay(displayVariantPythiaModxo);
        }
    }
    if (lcdMode == 4) {
        if (lcdModel == 0) {
            return displayFactory::getDisplay(displayVariantHD44780LPC);
        }
        if (lcdModel == 1) {
            return displayFactory::getDisplay(displayVariantLCDXXXXLPC);
        }
    }
    return NULL;
}

supportInfo modchipModxo::getSupportInfo(bool current) {
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    uint8_t lcdModel = settingsManager::getLcdModel(current);
    supportInfo info;
    info.supportsLed = true;
    info.supportsLcd = true;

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

    info.supportsRecovery = false;
    return info;
}

uint8_t modchipModxo::getLcdModeCount() {
    return 5;
}

char* modchipModxo::getLcdModeString(uint8_t lcdMode) {
    if (lcdMode == 1) {
        return strdup("Legacy I2C");
    } else if (lcdMode == 2) {
        return strdup("Legacy SPI2PAR");
	} else if (lcdMode == 3) {
        return strdup("Expansion");
    } else if (lcdMode == 4) {
        return strdup("SMBUS");
    }
    return strdup("Disabled");
}

uint8_t modchipModxo::getLcdModelCount(bool current) {
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    if (lcdMode == 1) {
        return 2;
    } else if (lcdMode == 2) {
        return 1;
    } else if (lcdMode == 3) {
        return 1;
    } else if (lcdMode == 4) {
        return 2;
    }
    return 0;
}

char* modchipModxo::getLcdModelString(bool current, uint8_t lcdModel) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return strdup("");
    }
    return driver->getModel();
}

uint8_t modchipModxo::getLcdAddressCount(bool current) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return 0;
    }
    return driver->getI2cAddressCount();
}

char* modchipModxo::getLcdAddressString(bool current, uint8_t lcdAddress) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return strdup("");
    }
    uint8_t address = driver->getI2cAddress(lcdAddress);
    char* result = stringUtility::formatString("0x%2X", address);
    return result;
}

void modchipModxo::lcdSetCursorPosition(uint8_t row, uint8_t col) {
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
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setCursorPosition(row, col);
}

void modchipModxo::lcdInit() {
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->init();
}

void modchipModxo::lcdPrintMessage(const char* message) {
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->printMessage(message);
}

void modchipModxo::lcdSetBacklight(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setBacklight(value);
}

void modchipModxo::lcdSetContrast(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setContrast(value);
}

// Private

void modchipModxo::setBank(uint8_t bank) {
    mBank = bank;
    outputByte(MODXO_REGISTER_BANKING, mBank);
}

uint8_t modchipModxo::getBank() {
    mBank = (inputByte(MODXO_REGISTER_BANKING) & 0x0f);
    return mBank;
}

bool modchipModxo::isEraseMemOffset(uint32_t memOffset) {
    return (memOffset % 4096) == 0;
}

bool modchipModxo::isProtectedMemOffset(uint32_t memOffset) {
    return false;
}

bool modchipModxo::isSettingsMemOffset(uint32_t memOffset) {
    if (memOffset >= 0xff000 && memOffset <= 0xfffff) {
        return true;
    }
    return false;
}

bool modchipModxo::sectorErase(uint32_t offset) {
    if (isProtectedMemOffset(offset)) {
        return true;
    }

    outputByte(MODXO_REGISTER_MEM_ERASE, 'D');
    outputByte(MODXO_REGISTER_MEM_ERASE, 'I');
    outputByte(MODXO_REGISTER_MEM_ERASE, 'E');
    outputByte(MODXO_REGISTER_MEM_ERASE, (uint8_t)(offset >> 12));
    return flashWait::port(MODXO_REGISTER_MEM_ERASE, true, 2);
}
