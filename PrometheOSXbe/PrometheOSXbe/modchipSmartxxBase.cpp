#include "modchipSmartxxBase.h"
#include "flashWait.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"
#include "fileSystem.h"

modchipSmartxxBase::modchipSmartxxBase(const smartxxChipDef& def) : mDef(def) {
    mBank = SMARTXX_BANK_BOOTLOADER;
    mSysConVer = inputByte(0xf701) & 0x0f;
    mSequenceAddressMangled = utils::smartxxMangleFlashAddress(0x555);
    mSequenceCommandMangled = utils::smartxxMangleCommand(0x55);
    mUnlockCycleAddressMangled = utils::smartxxMangleFlashAddress(0xAAA);
    mUnlockCycleCommandMangled = utils::smartxxMangleCommand(0xAA);
}

void modchipSmartxxBase::setLedColor(uint8_t ledColor) {
    // outputByte(SMARTXX_REGISTER_LED, ledColor);
}

char* modchipSmartxxBase::getName() {
    return strdup(mDef.name);
}

uint32_t modchipSmartxxBase::getSlotCount() {
    return mDef.slotCount;
}

uint32_t modchipSmartxxBase::getFlashSize(bool recovery) {
    return recovery ? 0 : mDef.flashSize;
}

void modchipSmartxxBase::disableRecovery() {
}

bool modchipSmartxxBase::isValidBankSize(uint32_t size) {
    return size == (256 * 1024) || size == (512 * 1024) || size == (1024 * 1024);
}

bool modchipSmartxxBase::isValidFlashSize(bool recovery, uint32_t size) {
    return size == getFlashSize(recovery);
}

const smartxxBankDef* modchipSmartxxBase::findBank(uint8_t bank) const {
    for (uint8_t i = 0; i < mDef.bankCount; i++) {
        if (mDef.banks[i].bank == bank) {
            return &mDef.banks[i];
        }
    }
    return NULL;
}

uint32_t modchipSmartxxBase::getBankSize(uint8_t bank) {
    const smartxxBankDef* def = findBank(bank);
    return def != NULL ? def->size : 0;
}

uint32_t modchipSmartxxBase::getBankMemOffset(uint8_t bank) {
    const smartxxBankDef* def = findBank(bank);
    return def != NULL ? def->memOffset : 0;
}

uint32_t modchipSmartxxBase::getBankStartOffset(uint8_t bank) {
    return 0;
}

uint8_t modchipSmartxxBase::getBankFromIdAndSlots(uint8_t id, uint8_t slots) {
    for (uint8_t i = 0; i < mDef.slotBankCount; i++) {
        if (mDef.slotBanks[i].id == id && mDef.slotBanks[i].slots == slots) {
            return mDef.slotBanks[i].bank;
        }
    }
    return 0;
}

utils::dataContainer* modchipSmartxxBase::readBank(uint8_t bank, bool is_backup) {
    setBank(mDef.fullFlashBank);
    uint32_t bankSize = getBankSize(bank);
    utils::dataContainer* dataContainer = new utils::dataContainer(bankSize);
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    memcpy(dataContainer->data, (void*)&lpcMemMap[getBankMemOffset(bank)], bankSize);

    if (is_backup && isXorBank(bank)) {
        uint32_t bankSize = getBankSize(bank);
        for (uint32_t i = 65536; i < bankSize; i++)
        {
            dataContainer->data[i] = dataContainer->data[i] ^ 0xD7;
        }
    }

    setBank(SMARTXX_BANK_BOOTLOADER);
    return dataContainer;
}

void modchipSmartxxBase::eraseBank(uint8_t bank, bool isUpdate) {
    setBank(mDef.fullFlashBank);

    setLedColor(LED_COLOR_AMBER);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint32_t memOffset = getBankMemOffset(bank);
    uint32_t bankSize = getBankSize(bank);

    uint32_t offset = 0;
    while (offset < bankSize) {
        uint32_t currentOffset = memOffset + offset;
        if (!(isUpdate && isSettingsMemOffset(currentOffset)) && isEraseMemOffset(currentOffset) && !isUnchanged(offset)) {
            if (!sectorErase(memOffset + offset)) {
                break;
            }
        }
        offset += 8192;
    }

    setBank(SMARTXX_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

void modchipSmartxxBase::writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(mDef.fullFlashBank);

    setLedColor(LED_COLOR_BLUE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint32_t memOffset = getBankMemOffset(bank);

    outputByte(SMARTXX_REGISTER_FLASH_ENABLE, 1);
    for (uint32_t i = 0; i < dataContainer->size; i++) {
        if (isUnchanged(i)) {
            continue;
        }
        if ((isUpdate && isSettingsMemOffset(memOffset + i)) || isProtectedMemOffset(memOffset + i) == true) {
            continue;
        }
        uint32_t flashOffset = memOffset + i;
        uint8_t value = (uint8_t)dataContainer->data[i];
        if (isXorBank(bank) && i >= 65536) {
            value = value ^ 0xD7;
        }

        lpcMemMap[mUnlockCycleAddressMangled] = mUnlockCycleCommandMangled;
        lpcMemMap[mSequenceAddressMangled] = mSequenceCommandMangled;
        lpcMemMap[mUnlockCycleAddressMangled] = utils::smartxxMangleCommand(0xA0);
        lpcMemMap[flashOffset] = value;
        if (!flashWait::programmed(&lpcMemMap[flashOffset], value)) {
            break;
        }
    }
    lpcMemMap[0] = utils::smartxxMangleCommand(0xF0);
    outputByte(SMARTXX_REGISTER_FLASH_ENABLE, 0);

    setBank(SMARTXX_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

bool modchipSmartxxBase::verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(mDef.fullFlashBank);

    utils::dataContainer* writtenData = readBank(bank, false);

    setLedColor(LED_COLOR_PURPLE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint32_t memOffset = getBankMemOffset(bank);

    bool ok = true;
    for (uint32_t i = 0; i < dataContainer->size; i++) {
        if ((isUpdate && isSettingsMemOffset(memOffset + i)) || isProtectedMemOffset(memOffset + i) == true) {
            continue;
        }
        uint8_t value = (uint8_t)dataContainer->data[i];
        if (isXorBank(bank) && i >= 65536) {
            value = value ^ 0xD7;
        }
        if ((uint8_t)writtenData->data[i] == value) {
            continue;
        }
        ok = false;
        break;
    }

    delete (writtenData);

    setBank(SMARTXX_BANK_BOOTLOADER);

#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
    return ok;
}

uint8_t modchipSmartxxBase::getFlashBankCount(bool recovery) {
    return recovery ? 0 : mDef.flashBankCount;
}

uint8_t modchipSmartxxBase::getFlashBank(bool recovery, uint8_t bank) {
    return recovery ? 0 : mDef.flashBanks[bank];
}

namespace {

void readSmartxxFlashIds(volatile uint8_t* lpcMemMap, uint32_t unlockCycleAddressMangled, uint8_t unlockCycleCommandMangled,
    uint32_t sequenceAddressMangled, uint8_t sequenceCommandMangled, uint8_t& manuf, uint8_t& devid) {
    utils::ioOutputByte(SMARTXX_REGISTER_FLASH_ENABLE, 1);

    lpcMemMap[unlockCycleAddressMangled] = unlockCycleCommandMangled;
    lpcMemMap[sequenceAddressMangled] = sequenceCommandMangled;
    lpcMemMap[unlockCycleAddressMangled] = utils::smartxxMangleCommand(0x90);
    manuf = utils::smartxxUnmangleCommandResponse(lpcMemMap[0]);
    devid = utils::smartxxUnmangleCommandResponse(lpcMemMap[2]);
    lpcMemMap[0] = utils::smartxxMangleCommand(0xF0);

    utils::ioOutputByte(SMARTXX_REGISTER_FLASH_ENABLE, 0);
}

} // namespace

uint8_t modchipSmartxxBase::getFlashManufacturerId() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    uint8_t manuf = 0;
    uint8_t devid = 0;
    readSmartxxFlashIds(lpcMemMap, mUnlockCycleAddressMangled, mUnlockCycleCommandMangled, mSequenceAddressMangled,
        mSequenceCommandMangled, manuf, devid);
    return manuf;
}

uint8_t modchipSmartxxBase::getFlashDeviceId() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    uint8_t manuf = 0;
    uint8_t devid = 0;
    readSmartxxFlashIds(lpcMemMap, mUnlockCycleAddressMangled, mUnlockCycleCommandMangled, mSequenceAddressMangled,
        mSequenceCommandMangled, manuf, devid);
    return devid;
}

uint8_t modchipSmartxxBase::getRecoveryFlashManufacturerId() {
    return 0;
}

uint8_t modchipSmartxxBase::getRecoveryFlashDeviceId() {
    return 0;
}

void modchipSmartxxBase::launchBank(uint8_t bank, uint8_t ledColor, bool safeMode) {
    utils::prepareScratch(safeMode);  
    setBank(bank);
    setLedColor(ledColor);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipSmartxxBase::launchTsop(bool safeMode) {
    utils::prepareScratch(safeMode);  

    outputByte(0xf705, 1);

    setLedColor(LED_COLOR_OFF);
    HalReturnToFirmware(RETURN_FIRMWARE_REBOOT);
}

void modchipSmartxxBase::launchRecovery(bool safeMode) {
}

#ifndef TOOLS

void modchipSmartxxBase::loadSettings(settingsState& settings) {
    setBank(mDef.settingsBank);

    setLedColor(LED_COLOR_WHITE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    memcpy(&settings, (void*)&lpcMemMap[mDef.settingsOffset], sizeof(settings));
    uint32_t checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), SETTINGS_BASE_SIZE - sizeof(uint32_t));

    setBank(SMARTXX_BANK_BOOTLOADER);

    if (checksum != settings.checksum) {
        settingsManager::initSettings();
        settingsManager::saveSettings();
    }

    setLedColor(settingsManager::getLedColor());
}

void modchipSmartxxBase::saveSettings(settingsState& settings) {
    setBank(mDef.settingsBank);

    settings.checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), SETTINGS_BASE_SIZE - sizeof(uint32_t));
    utils::dataContainer* settingsData = new utils::dataContainer((char*)&settings, SETTINGS_BASE_SIZE, SETTINGS_BASE_SIZE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    setLedColor(LED_COLOR_AMBER);
    sectorErase(mDef.settingsOffset);

    setLedColor(LED_COLOR_BLUE);

    outputByte(SMARTXX_REGISTER_FLASH_ENABLE, 1);
    for (uint32_t i = 0; i < settingsData->size; i++) {
        uint8_t value = (uint8_t)settingsData->data[i];
        lpcMemMap[mUnlockCycleAddressMangled] = mUnlockCycleCommandMangled;
        lpcMemMap[mSequenceAddressMangled] = mSequenceCommandMangled;
        lpcMemMap[mUnlockCycleAddressMangled] = utils::smartxxMangleCommand(0xA0);
        lpcMemMap[mDef.settingsOffset + i] = value;
        if (!flashWait::programmed(&lpcMemMap[mDef.settingsOffset + i], value)) {
            break;
        }
    }
    lpcMemMap[0] = utils::smartxxMangleCommand(0xF0);
    outputByte(SMARTXX_REGISTER_FLASH_ENABLE, 0);

    delete (settingsData);

    setBank(SMARTXX_BANK_BOOTLOADER);

    setLedColor(settingsManager::getLedColor());
}

#endif

// Private

void modchipSmartxxBase::setBank(uint8_t bank) {
    mBank = bank;
    outputByte(SMARTXX_REGISTER_BANKING, bank);
}

uint8_t modchipSmartxxBase::getBank() {
    return mBank;
}

bool modchipSmartxxBase::isEraseMemOffset(uint32_t memOffset) {
    for (uint8_t i = 0; i < mDef.eraseRangeCount; i++) {
        const smartxxEraseRange& range = mDef.eraseRanges[i];
        if (memOffset >= range.first && memOffset <= range.last) {
            return (memOffset % range.sector) == 0;
        }
    }
    return false;
}

bool modchipSmartxxBase::isProtectedMemOffset(uint32_t memOffset) {
    return false;
}

bool modchipSmartxxBase::isSettingsMemOffset(uint32_t memOffset) {
    return memOffset >= mDef.settingsOffset && memOffset <= mDef.settingsOffset + 0xffff;
}

bool modchipSmartxxBase::isXorBank(uint8_t bank) const {
    return bank == SMARTXX_BANK_BOOTLOADER || bank == mDef.xorBank;
}

bool modchipSmartxxBase::sectorErase(uint32_t offset) {
    if (isProtectedMemOffset(offset)) {
        return true;
    }

    uint32_t mangledOffset = utils::smartxxMangleFlashAddress(offset);

    outputByte(SMARTXX_REGISTER_FLASH_ENABLE, 1);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[mUnlockCycleAddressMangled] = mUnlockCycleCommandMangled;
    lpcMemMap[mSequenceAddressMangled] = mSequenceCommandMangled;
    lpcMemMap[mUnlockCycleAddressMangled] = utils::smartxxMangleCommand(0x80);
    lpcMemMap[mUnlockCycleAddressMangled] = mUnlockCycleCommandMangled;
    lpcMemMap[mSequenceAddressMangled] = mSequenceCommandMangled;
    lpcMemMap[mangledOffset] = utils::smartxxMangleCommand(0x30);
    const bool done = flashWait::erased(&lpcMemMap[mangledOffset]);
    lpcMemMap[0] = utils::smartxxMangleCommand(0xF0);

    outputByte(SMARTXX_REGISTER_FLASH_ENABLE, 0);
    return done;
}
