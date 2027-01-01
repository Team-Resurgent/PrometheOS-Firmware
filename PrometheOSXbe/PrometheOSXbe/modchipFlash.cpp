#include "modchipFlash.h"
#include "flashWait.h"
#include "crc32.h"
#include "globalDefines.h"
#include "settingsManager.h"

void modchipFlash::restoreLedColor() {
#ifndef TOOLS
    setLedColor(settingsManager::getLedColor());
#else
    setLedColor(LED_COLOR_GREEN);
#endif
}

utils::dataContainer* modchipFlash::readBank(uint8_t bank, bool is_backup) {
    setBank(bank);
    uint32_t bankSize = getBankSize(bank);
    utils::dataContainer* dataContainer = new utils::dataContainer(bankSize);
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)(LPC_MEMORY_BASE + getBankStartOffset(bank));
    memcpy(dataContainer->data, (void*)&lpcMemMap[0], bankSize);
    setBank(bootloaderBank());
    return dataContainer;
}

void modchipFlash::eraseBank(uint8_t bank, bool isUpdate) {
    setBank(bank);

    setLedColor(LED_COLOR_AMBER);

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
        offset += eraseStep();
    }

    setBank(bootloaderBank());

    restoreLedColor();
}

void modchipFlash::writeBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(bank);

    setLedColor(LED_COLOR_BLUE);

    if (writable()) {
        volatile uint8_t* lpcMemMap = (volatile uint8_t*)(LPC_MEMORY_BASE + getBankStartOffset(bank));

        uint32_t memOffset = getBankMemOffset(bank);
        uint32_t startOffset = getBankStartOffset(bank);

        for (uint32_t i = 0; i < dataContainer->size; i++) {
            if (isUnchanged(i)) {
                continue;
            }
            if ((isUpdate && isSettingsMemOffset(memOffset + startOffset + i)) || isProtectedMemOffset(memOffset + startOffset + i) == true) {
                continue;
            }
            if (!programByte(lpcMemMap, i, (uint8_t)dataContainer->data[i])) {
                break;
            }
        }
        resetFlash(lpcMemMap);
    }

    setBank(bootloaderBank());

    restoreLedColor();
}

bool modchipFlash::verifyBank(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    setBank(bank);

    utils::dataContainer* writtenData = readBank(bank, false);

    setLedColor(LED_COLOR_PURPLE);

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

    setBank(bootloaderBank());

    restoreLedColor();
    return ok;
}

bool modchipFlash::programByte(volatile uint8_t* lpcMemMap, uint32_t i, uint8_t value) {
    lpcMemMap[0x5555] = 0xAA;
    lpcMemMap[0x2AAA] = 0x55;
    lpcMemMap[0x5555] = 0xA0;
    lpcMemMap[i] = value;
    return flashWait::programmed(&lpcMemMap[i], value);
}

#ifndef TOOLS

void modchipFlash::loadSettings(settingsState& settings) {
    setBank(settingsBank());

    setLedColor(LED_COLOR_WHITE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    memcpy(&settings, (void*)&lpcMemMap[settingsOffset()], sizeof(settings));
    uint32_t checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), SETTINGS_BASE_SIZE - sizeof(uint32_t));

    setBank(bootloaderBank());

    if (checksum != settings.checksum) {
        settingsManager::initSettings();
        settingsManager::saveSettings();
    }

    setLedColor(settingsManager::getLedColor());
}

void modchipFlash::saveSettings(settingsState& settings) {
    if (!writable()) {
        return;
    }

    setBank(settingsBank());

    settings.checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), SETTINGS_BASE_SIZE - sizeof(uint32_t));
    utils::dataContainer* settingsData = new utils::dataContainer((char*)&settings, SETTINGS_BASE_SIZE, SETTINGS_BASE_SIZE);

    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    setLedColor(LED_COLOR_AMBER);
    sectorErase(settingsOffset());

    setLedColor(LED_COLOR_BLUE);
    for (uint32_t i = 0; i < settingsData->size; i++) {
        if (!programByte(lpcMemMap, settingsOffset() + i, (uint8_t)settingsData->data[i])) {
            break;
        }
    }
    resetFlash(lpcMemMap);

    delete (settingsData);

    setBank(bootloaderBank());

    setLedColor(settingsManager::getLedColor());
}

#endif
