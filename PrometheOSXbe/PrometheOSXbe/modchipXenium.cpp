#include "modchipXenium.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"

// Bank1_256k      =  3  0x000000 - 0x03ffff  Sector Size 65536  Total  262144
// Bank2_256k      =  4  0x040000 - 0x07ffff  Sector Size 65536  Total  262144
// Bank3_256k      =  5  0x080000 - 0x0bffff  Sector Size 65536  Total  262144
// Bank4_256k      =  6  0x0c0000 - 0x0fffff  Sector Size 65536  Total  262144
// Bank1_512k      =  7  0x000000 - 0x07ffff  Sector Size 65536  Total  524288
// Bank2_512k      =  8  0x080000 - 0x0fffff  Sector Size 65536  Total  524288
// Bank1_1024k     =  9  0x000000 - 0x0fffff  Sector Size 65536  Total 1048576
// Bank_PrometheOS =  2  0x100000 - 0x17ffff  Sector Size 65536  Total  524288
// Bank_Bootloader =  1  0x180000 - 0x1bffff  Sector Size 65536  Total  262144
// Bank_Recovery   = 10  0x1c0000 - 0x1fffff  See Below          Total  262144

// 0x1c0000 - 0x1effff  Sector Size 65536
// 0x1f0000 - 0x1f7fff  Sector Size 32768
// 0x1f8000 - 0x1fbfff  Sector Size 8192
// 0x1fc000 - 0x1fffff  Sector Size 16384

// 0x1c0000 - 0x1dffff  Total 131072 (Protected - Installer Logo (IOpen Xenium))
// 0x1e0000 - 0x1f7fff  Total 98304  (PrometheOS Continued)
// 0x1f8000 - 0x1f9fff  Total 8192   (Protected)
// 0x1fa000 - 0x1fbfff  Total 8192   (Settings)
// 0x1fc000 - 0x1fffff  Total 16384  (Spare)

// 4MB OpenXenium (MX29LV320ET top boot, A21 driven by CPLD pin P8)
// A21 = NOT bank bit 7, so the standard 2MB layout above lives in the upper half of the chip
// unchanged. Offsets in this file (and in full flash backups / restores) are the software view:
// the extra 2MB in the lower half of the chip appears at 0x200000 - 0x3fffff, and a bank code
// with bit 7 set (0x80 + code) maps to the code's standard offset + 0x200000. 64K sectors.
// Slots 4-7   0x83-0x89  0x200000 - 0x2fffff  4x256K / 2x512K / 1x1024K like slots 0-3
// Slots 8-9   0x82       0x300000 - 0x37ffff  512K
// Slot  10    0x81       0x380000 - 0x3bffff  256K
// Slot  11    0x8a       0x3c0000 - 0x3fffff  256K
// Slots 8-11  0x8c       0x300000 - 0x3fffff  1024K
// On the 4MB top boot chip 0x1f0000 - 0x1fffff (chip 0x3f0000) is eight 8192 byte sectors.

modchipXenium::modchipXenium() {
    InitializeCriticalSection(&mMutex);
    uint8_t bank = XENIUM_BANK_BOOTLOADER;
    displaySPI2PARXenium::getInstance()->setBankValue(bank);
    uint8_t spi = inputByte(XENIUM_REGISTER_BANKING) & 0x70;
    displaySPI2PARXenium::getInstance()->setSpiValue(spi);
    mIs4mb = detect4mbCpld() && detect4mbFlash();
}

void modchipXenium::setLedColor(uint8_t ledColor) {
    outputByte(XENIUM_REGISTER_LED, ledColor);
}

char* modchipXenium::getName() {
    return strdup("Xenium");
}

uint32_t modchipXenium::getSlotCount() {
    return mIs4mb ? 12 : 4;
}

uint32_t modchipXenium::getFlashSize(bool recovery) {
    return recovery ? 0 : ((mIs4mb ? 4 : 2) * 1024 * 1024);
}

void modchipXenium::disableRecovery() {
}

bool modchipXenium::isValidBankSize(uint32_t size) {
    return size == (256 * 1024) || size == (512 * 1024) || size == (1024 * 1024);
}

bool modchipXenium::isValidFlashSize(bool recovery, uint32_t size) {
    // A 4MB chip still accepts a standard 2MB image, which leaves the extended region alone.
    if (recovery == false && mIs4mb && size == (2 * 1024 * 1024)) {
        return true;
    }
    return size == getFlashSize(recovery);
}

// Size and offset of a bank code in the standard 2MB layout (bit 7 ignored).
namespace {

uint32_t getBaseBankSize(uint8_t code) {
    switch (code) {
    case XENIUM_BANK_BOOTLOADER:
    case XENIUM_BANK_PROMETHEOS2:
    case XENIUM_BANK_SLOT1_256K:
    case XENIUM_BANK_SLOT2_256K:
    case XENIUM_BANK_SLOT3_256K:
    case XENIUM_BANK_SLOT4_256K:
        return 256 * 1024;
    case XENIUM_BANK_PROMETHEOS1:
    case XENIUM_BANK_SLOT1_512K:
    case XENIUM_BANK_SLOT2_512K:
        return 512 * 1024;
    case XENIUM_BANK_SLOT1_1024K:
    case XENIUM_BANK_UPPER_1024K:
        return 1024 * 1024;
    }
    return 0;
}

uint32_t getBaseBankMemOffset(uint8_t code) {
    switch (code) {
    case XENIUM_BANK_SLOT1_256K:
    case XENIUM_BANK_SLOT1_512K:
    case XENIUM_BANK_SLOT1_1024K:
        return 0x000000;
    case XENIUM_BANK_SLOT2_256K:
        return 0x040000;
    case XENIUM_BANK_SLOT3_256K:
    case XENIUM_BANK_SLOT2_512K:
        return 0x080000;
    case XENIUM_BANK_SLOT4_256K:
        return 0x0c0000;
    case XENIUM_BANK_PROMETHEOS1:
    case XENIUM_BANK_UPPER_1024K:
        return 0x100000;
    case XENIUM_BANK_BOOTLOADER:
        return 0x180000;
    case XENIUM_BANK_PROMETHEOS2:
        return 0x1c0000;
    }
    return 0;
}

} // namespace

uint32_t modchipXenium::getBankSize(uint8_t bank) {
    if ((bank & XENIUM_BANK_EXT_FLAG) != 0 && mIs4mb == false) {
        return 0;
    }
    return getBaseBankSize(bank & 0x0f);
}

uint32_t modchipXenium::getBankMemOffset(uint8_t bank) {
    uint32_t extOffset = (bank & XENIUM_BANK_EXT_FLAG) != 0 ? 0x200000 : 0;
    return extOffset + getBaseBankMemOffset(bank & 0x0f);
}

uint32_t modchipXenium::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipXenium::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    if (id == 0 && slots == 1) {
        return XENIUM_BANK_SLOT1_256K;
    }
    if (id == 1 && slots == 1) {
        return XENIUM_BANK_SLOT2_256K;
    }
    if (id == 2 && slots == 1) {
        return XENIUM_BANK_SLOT3_256K;
    }
    if (id == 3 && slots == 1) {
        return XENIUM_BANK_SLOT4_256K;
    }
    if (id == 0 && slots == 2) {
        return XENIUM_BANK_SLOT1_512K;
    }
    if (id == 2 && slots == 2) {
        return XENIUM_BANK_SLOT2_512K;
    }
    if (id == 0 && slots == 4) {
        return XENIUM_BANK_SLOT1_1024K;
    }
    if (mIs4mb == false || id < 4) {
        return 0;
    }
    // Slots 4-7: the extra 2MB's first 1MB, same bank codes as slots 0-3 with bit 7 set.
    if (id < 8) {
        uint8_t bank = getBankFromIdAndSlots(id - 4, slots);
        return bank == 0 ? 0 : (uint8_t)(XENIUM_BANK_EXT_FLAG | bank);
    }
    // Slots 8-11: the extra 2MB's second 1MB, reached through the system bank codes.
    // There is no code for a lone 256K bank at slot 8 or 9.
    if (id == 8 && slots == 2) {
        return XENIUM_BANK_EXT_SLOT3_512K;
    }
    if (id == 10 && slots == 1) {
        return XENIUM_BANK_EXT_SLOT7_256K;
    }
    if (id == 11 && slots == 1) {
        return XENIUM_BANK_EXT_SLOT8_256K;
    }
    if (id == 8 && slots == 4) {
        return XENIUM_BANK_EXT_SLOT2_1024K;
    }
    return 0;
}

bool modchipXenium::isValidSlot(uint8_t id, uint8_t slots) {
    // Slots 0-3 are the standard 1MB user area and slots 4-7 the first 1MB of the extra 2MB,
    // both take any aligned bank size. Slots 8-11 can not hold a 256K bank at 8 or 9.
    return getBankFromIdAndSlots(id, slots) != 0;
}

utils::dataContainer* modchipXenium::readBank(uint8_t bank, bool is_backup) {
    setBank(bank);
    uint32_t bankSize = getBankSize(bank);
    utils::dataContainer* dataContainer = new utils::dataContainer(bankSize);
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)(LPC_MEMORY_BASE + getBankStartOffset(bank));
    memcpy(dataContainer->data, (void*)&lpcMemMap[0], bankSize);
    setBank(XENIUM_BANK_BOOTLOADER);
    return dataContainer;
}

void modchipXenium::eraseBank(uint8_t bank, bool isUpdate) {
    setBank(bank);

    setLedColor(LED_COLOR_AMBER);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint32_t memOffset = getBankMemOffset(bank);
    uint32_t startOffset = getBankStartOffset(bank);
    uint32_t bankSize = getBankSize(bank);

    uint32_t offset = 0;
    while (offset < bankSize) {
        uint32_t currentOffset = memOffset + startOffset + offset;
        if (!(isUpdate && isSettingsMemOffset(currentOffset)) && isEraseMemOffset(currentOffset)) {
            sectorErase(offset);
        }
        offset += 8192;
    }

    setBank(XENIUM_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

void modchipXenium::writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(bank);

    setLedColor(LED_COLOR_BLUE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)(LPC_MEMORY_BASE + getBankStartOffset(bank));

    uint32_t memOffset = getBankMemOffset(bank);
    uint32_t startOffset = getBankStartOffset(bank);

    for (uint32_t i = 0; i < dataContainer->size; i++) {
        if ((isUpdate && isSettingsMemOffset(memOffset + startOffset + i)) || isProtectedMemOffset(memOffset + startOffset + i) == true) {
            continue;
        }
        uint8_t value = (uint8_t)dataContainer->data[i];
        lpcMemMap[0xAAAA] = 0xAA;
        lpcMemMap[0x5555] = 0x55;
        lpcMemMap[0xAAAA] = 0xA0;
        lpcMemMap[i] = value;
        while (lpcMemMap[i] != value)
            ;
    }
    lpcMemMap[0] = 0xf0;

    setBank(XENIUM_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

bool modchipXenium::verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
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

    setBank(XENIUM_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
    return ok;
}

uint8_t modchipXenium::getFlashBankCount(bool recovery) {
    return recovery ? 0 : (mIs4mb ? 9 : 7);
}

uint8_t modchipXenium::getFlashBank(bool recovery, uint8_t bank) {
    const uint8_t banks[] = {
        XENIUM_BANK_SLOT1_256K,
        XENIUM_BANK_SLOT2_256K,
        XENIUM_BANK_SLOT3_256K,
        XENIUM_BANK_SLOT4_256K,
        XENIUM_BANK_BOOTLOADER,
        XENIUM_BANK_PROMETHEOS1,
        XENIUM_BANK_PROMETHEOS2,
        XENIUM_BANK_EXT_SLOT1_1024K,
        XENIUM_BANK_EXT_SLOT2_1024K,
    };
    return recovery ? 0 : banks[bank];
}

bankType modchipXenium::getFlashBankType(bool recovery, uint8_t bank) {
    const bankType banks[] = {
        bankTypeUser,
        bankTypeUser,
        bankTypeUser,
        bankTypeUser,
        bankTypeSystem,
        bankTypeSystem,
        bankTypeSystem,
        bankTypeUser,
        bankTypeUser,
    };
    return recovery ? bankTypeUser : banks[bank];
}

utils::dataContainer* modchipXenium::readFlash(bool recovery) {
    utils::dataContainer* result = new utils::dataContainer(getFlashSize(recovery));
    for (uint8_t i = 0; i < getFlashBankCount(recovery); i++) {
        uint8_t bank = getFlashBank(recovery, i);
        uint32_t memOffset = getBankMemOffset(bank);
        utils::dataContainer* bankData = readBank(bank, false);
        memcpy(result->data + memOffset, bankData->data, bankData->size);
        delete (bankData);
    }
    return result;
}

namespace {

void readXeniumFlashIds(volatile uint8_t* lpcMemMap, uint8_t& manuf, uint8_t& devid) {
    lpcMemMap[0xAAAA] = 0xAA;
    lpcMemMap[0x5555] = 0x55;
    lpcMemMap[0xAAAA] = 0x90;
    manuf = lpcMemMap[0];
    devid = lpcMemMap[2];
    lpcMemMap[0] = 0xF0;
}

} // namespace

uint8_t modchipXenium::getFlashManufacturerId() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    uint8_t manuf = 0;
    uint8_t devid = 0;
    readXeniumFlashIds(lpcMemMap, manuf, devid);
    return manuf;
}

uint8_t modchipXenium::getFlashDeviceId() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    uint8_t manuf = 0;
    uint8_t devid = 0;
    readXeniumFlashIds(lpcMemMap, manuf, devid);
    return devid;
}

uint8_t modchipXenium::getRecoveryFlashManufacturerId() {
    return 0;
}

uint8_t modchipXenium::getRecoveryFlashDeviceId() {
    return 0;
}

void modchipXenium::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(bank);
    setLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipXenium::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(XENIUM_BANK_TSOP);
    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipXenium::launchRecovery(bool safeMode) {
}

#ifndef TOOLS

void modchipXenium::loadSettings(settingsState& settings) {
    setBank(XENIUM_SETTINGS_BANK);

    setLedColor(LED_COLOR_WHITE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    memcpy(&settings, (void*)&lpcMemMap[XENIUM_SETTINGS_OFFSET], sizeof(settings));
    uint32_t checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), sizeof(settings) - sizeof(uint32_t));

    setBank(XENIUM_BANK_BOOTLOADER);

    if (checksum != settings.checksum ||
        versioning::compareVersion(settings.version, settingsManager::getVersion()) != 0) {
        settingsManager::initSettings();
        settingsManager::saveSettings();
    }

    setLedColor(settingsManager::getLedColor());
}

void modchipXenium::saveSettings(settingsState& settings) {
    setBank(XENIUM_SETTINGS_BANK);

    settings.checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), sizeof(settings) - sizeof(uint32_t));
    utils::dataContainer* settingsData = new utils::dataContainer((char*)&settings, sizeof(settings), sizeof(settings));

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    setLedColor(LED_COLOR_AMBER);
    sectorErase(XENIUM_SETTINGS_OFFSET);

    setLedColor(LED_COLOR_BLUE);
    for (uint32_t i = 0; i < settingsData->size; i++) {
        uint8_t value = (uint8_t)settingsData->data[i];
        lpcMemMap[0xAAAA] = 0xAA;
        lpcMemMap[0x5555] = 0x55;
        lpcMemMap[0xAAAA] = 0xA0;
        lpcMemMap[XENIUM_SETTINGS_OFFSET + i] = value;
        while (lpcMemMap[XENIUM_SETTINGS_OFFSET + i] != value)
            ;
    }
    lpcMemMap[0] = 0xF0;

    delete (settingsData);

    setBank(XENIUM_BANK_BOOTLOADER);

    setLedColor(settingsManager::getLedColor());
}

#endif

displayDriver* modchipXenium::getDisplayDriver(bool current) {
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    uint8_t lcdModel = settingsManager::getLcdModel(current);
    if (lcdMode == 1) {
        if (lcdModel == 0) {
            return displayFactory::getDisplay(displayVariantSPI2PARXenium);
        }
    }
    if (lcdMode == 2) {
        if (lcdModel == 0) {
            return displayFactory::getDisplay(displayVariantHD44780LPC);
        }
        if (lcdModel == 1) {
            return displayFactory::getDisplay(displayVariantLCDXXXXLPC);
        }
    }
    return NULL;
}

supportInfo modchipXenium::getSupportInfo(bool current) {
    uint8_t lcdMode = settingsManager::getLcdMode(current);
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

uint8_t modchipXenium::getLcdModeCount() {
    return 3;
}

char* modchipXenium::getLcdModeString(uint8_t lcdMode) {
    if (lcdMode == 1) {
        return strdup("SPI2PAR");
    }
    if (lcdMode == 2) {
        return strdup("SMBUS");
    }
    return strdup("Disabled");
}

uint8_t modchipXenium::getLcdModelCount(bool current) {
    uint8_t lcdMode = settingsManager::getLcdMode(current);
    if (lcdMode == 1) {
        return 1;
    }
    if (lcdMode == 2) {
        return 2;
    }
    return 0;
}

char* modchipXenium::getLcdModelString(bool current, uint8_t lcdModel) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return strdup("");
    }
    return driver->getModel();
}

uint8_t modchipXenium::getLcdAddressCount(bool current) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return 0;
    }
    return driver->getI2cAddressCount();
}

char* modchipXenium::getLcdAddressString(bool current, uint8_t lcdAddress) {
    displayDriver* driver = getDisplayDriver(current);
    if (driver == NULL) {
        return strdup("");
    }
    uint8_t address = driver->getI2cAddress(lcdAddress);
    char* result = stringUtility::formatString("0x%2X", address);
    return result;
}

void modchipXenium::lcdSetCursorPosition(uint8_t row, uint8_t col) {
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
    EnterCriticalSection(&mMutex);
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setCursorPosition(row, col);
    LeaveCriticalSection(&mMutex);
}

void modchipXenium::lcdInit() {
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    EnterCriticalSection(&mMutex);
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->init();
    LeaveCriticalSection(&mMutex);
}

void modchipXenium::lcdPrintMessage(const char* message) {
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    EnterCriticalSection(&mMutex);
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->printMessage(message);
    LeaveCriticalSection(&mMutex);
}

void modchipXenium::lcdSetBacklight(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    EnterCriticalSection(&mMutex);
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setBacklight(value);
    LeaveCriticalSection(&mMutex);
}

void modchipXenium::lcdSetContrast(uint8_t value) {
    if (value > 100) {
        value = 100;
    }
    displayDriver* driver = getDisplayDriver(true);
    if (driver == NULL) {
        return;
    }
    EnterCriticalSection(&mMutex);
    driver->setAddress(settingsManager::getLcdAddress(true));
    driver->setContrast(value);
    LeaveCriticalSection(&mMutex);
}

// Private

void modchipXenium::setBank(uint8_t bank) {
    EnterCriticalSection(&mMutex);
    displaySPI2PARXenium::getInstance()->setBankValue(bank);
    uint8_t spi = displaySPI2PARXenium::getInstance()->getSpiValue();
    outputByte(XENIUM_REGISTER_BANKING, (spi | bank));
    LeaveCriticalSection(&mMutex);
}

uint8_t modchipXenium::getBank() {
    EnterCriticalSection(&mMutex);
    uint8_t bank = (inputByte(XENIUM_REGISTER_BANKING) & (XENIUM_BANK_EXT_FLAG | 0x0f));
    displaySPI2PARXenium::getInstance()->setBankValue(bank);
    LeaveCriticalSection(&mMutex);
    return bank;
}

bool modchipXenium::isEraseMemOffset(uint32_t memOffset) {
    if (mIs4mb) {
        // MX29LV320ET style top boot: 64K sectors everywhere except the top 64K of the chip,
        // which is the top of the standard layout (A21 high) and is eight 8K sectors.
        if (memOffset >= 0x1f0000 && memOffset <= 0x1fffff) {
            return (memOffset % 8192) == 0;
        }
        if (memOffset <= 0x3fffff) {
            return (memOffset % 65536) == 0;
        }
        return false;
    }
    if (memOffset >= 0x000000 && memOffset <= 0x1effff) {
        return (memOffset % 65536) == 0;
    }
    if (memOffset >= 0x1f0000 && memOffset <= 0x1f7fff) {
        return (memOffset % 32768) == 0;
    }
    if (memOffset >= 0x1f8000 && memOffset <= 0x1fbfff) {
        return (memOffset % 8192) == 0;
    }
    if (memOffset >= 0x1fc000 && memOffset <= 0x1fffff) {
        return (memOffset % 16384) == 0;
    }
    return false;
}

bool modchipXenium::isProtectedMemOffset(uint32_t memOffset) {
    if (memOffset >= 0x1c0000 && memOffset <= 0x1dffff) {
        return true;
    }
    return false;
}

bool modchipXenium::isSettingsMemOffset(uint32_t memOffset) {
    if (memOffset >= 0x1fa000 && memOffset <= 0x1fbfff) {
        return true;
    }
    return false;
}

// 4MB OpenXenium CPLDs read 0xEF bit 7 back as written (A21 select). Older CPLDs, and genuine
// Xeniums with the recovery switch off, always read it as 1. Selecting the bootloader bank with
// bit 7 clear is what PrometheOS runs in anyway, so this changes nothing on any CPLD.
bool modchipXenium::detect4mbCpld() {
    uint8_t spi = displaySPI2PARXenium::getInstance()->getSpiValue();
    outputByte(XENIUM_REGISTER_BANKING, (uint8_t)(spi | XENIUM_BANK_BOOTLOADER));
    bool result = (inputByte(XENIUM_REGISTER_BANKING) & XENIUM_BANK_EXT_FLAG) == 0;
    utils::debugPrint("Xenium CPLD 4MB support %s\n", result ? "yes" : "no");
    return result;
}

// Asks the flash for its CFI geometry. Byte mode: query is 0x98 at 0xAA, "QRY" at 0x20/0x22/0x24
// and the device size (2^n bytes) at 0x4E. Falls back on known 32Mbit top boot device ids if the
// chip does not answer CFI. A 4MB chip only works with the A21 OpenXenium CPLD, so this relies on
// the CPLD and the chip being fitted together.
bool modchipXenium::detect4mbFlash() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    lpcMemMap[0] = 0xF0;
    lpcMemMap[0xAA] = 0x98;
    bool cfi = lpcMemMap[0x20] == 'Q' && lpcMemMap[0x22] == 'R' && lpcMemMap[0x24] == 'Y';
    uint8_t sizePower = lpcMemMap[0x4E];
    lpcMemMap[0] = 0xF0;

    if (cfi) {
        utils::debugPrint("Xenium flash CFI size 2^%i\n", sizePower);
        return sizePower >= 22;
    }

    uint8_t manuf = 0;
    uint8_t devid = 0;
    readXeniumFlashIds(lpcMemMap, manuf, devid);
    utils::debugPrint("Xenium flash id %02X:%02X (no CFI)\n", manuf, devid);
    // MX29LV320T/ET (Macronix), AM29LV320DT (AMD/Spansion)
    return (manuf == 0xC2 && devid == 0xA7) || (manuf == 0x01 && devid == 0xF6);
}

void modchipXenium::sectorErase(uint32_t offset) {
    if (isProtectedMemOffset(offset)) {
        return;
    }
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0xAAAA] = 0xAA;
    lpcMemMap[0x5555] = 0x55;
    lpcMemMap[0xAAAA] = 0x80;
    lpcMemMap[0xAAAA] = 0xAA;
    lpcMemMap[0x5555] = 0x55;
    lpcMemMap[offset] = 0x30;
    while (lpcMemMap[0] != lpcMemMap[0])
        ;
    lpcMemMap[0] = 0xF0;
}
