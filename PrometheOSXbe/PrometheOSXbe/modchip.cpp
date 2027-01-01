#include "modchip.h"
#include "xboxinternals.h"
#include "globalTypes.h"
#include "modchipXenium.h"
#include "globalDefines.h"

#include <conio.h>

namespace {

// One flag per 4K of a bank
bool mUnchanged[1024];

} // namespace

bool modchip::isUnchanged(uint32_t bankOffset) {
    return (bankOffset >> 12) < 1024 && mUnchanged[bankOffset >> 12];
}

void modchip::clearUnchangedSectors() {
    memset(mUnchanged, 0, sizeof(mUnchanged));
}

void modchip::markUnchangedSectors(uint8_t bank, utils::dataContainer* dataContainer, bool isUpdate) {
    clearUnchangedSectors();
    if (!canSkipSectors(bank)) {
        return;
    }

    utils::dataContainer* current = readBank(bank, false);
    const uint32_t base = getBankMemOffset(bank) + getBankStartOffset(bank);
    const uint32_t size = dataContainer->size < current->size ? dataContainer->size : current->size;

    uint32_t start = 0;
    while (start < size) {
        uint32_t end = start + 4096;
        while (end < size && !isEraseMemOffset(base + end)) {
            end += 4096;
        }

        bool same = end <= size;
        for (uint32_t i = start; i < end && same; i++) {
            if ((isUpdate && isSettingsMemOffset(base + i)) || isProtectedMemOffset(base + i)) {
                continue;
            }
            same = current->data[i] == dataContainer->data[i];
        }
        for (uint32_t i = start; i < end && same && (i >> 12) < 1024; i += 4096) {
            mUnchanged[i >> 12] = true;
        }
        start = end;
    }

    delete (current);
}

uint8_t modchip::inputByte(uint16_t port) {
    return (uint8_t)_inp(port);
}

void modchip::outputByte(uint16_t port, uint8_t value) {
    _outp(port, value);
}

modchipType modchip::detectModchip() {
    // Let's do a dummy read to prime X3, otherwise ID commands won't work after a hotswap
    ((volatile uint8_t*)LPC_MEMORY_BASE)[0];

    // 0xEE always reads 0x55 on a Xenium, but the CPLD can miss the first read after an XBE is launched.
    bool isXenium = false;
    for (int retry = 0; retry < 5 && isXenium == false; retry++) {
        isXenium = (inputByte(0xEE) & ~XENIUM_LED_A22_READ_BIT) == 0x55;
    }
    if (isXenium)
    {
        // Same CPLD registers, the flash id tells the sizes apart
        if (modchipXenium::detect8mb()) {
            return modchipTypeXenium8mb;
        }
        return modchipXenium::detect4mb() ? modchipTypeXenium4mb : modchipTypeXenium;
    }
    if (inputByte(0xf500) == 0xE1) {
        return modchipTypeXecuter;
    }
    if (inputByte(0xdead) == 0xaf) {
        return modchipTypeModxo;
    }

    uint8_t aladdin_smartxx_id = inputByte(0xf701);
    if (aladdin_smartxx_id == 0x11) // Lattice Based
    {
        return modchipTypeAladdin1mb;
    }
    if (aladdin_smartxx_id == 0x15) // Xilinx Based
    {
        return modchipTypeAladdin1mb;
    }
    if (aladdin_smartxx_id == 0x69) // Latice Based
    {
        return modchipTypeAladdin2mb;
    }
    if (aladdin_smartxx_id == 0x79) // Xilinx Based
    {
        return modchipTypeAladdin2mb;
    }

    // aladdin_smartxx_id == 0x9 = 2mb
    aladdin_smartxx_id = aladdin_smartxx_id & 0xf;

    if (aladdin_smartxx_id == 0x5) {
        return modchipTypeSmartxxOpx;
    }

    if (aladdin_smartxx_id == 0x1 || aladdin_smartxx_id == 0x2 || aladdin_smartxx_id == 0x8) {
        return modchipTypeSmartxx;
    }

    if (inputByte(0x1912) != 0xff) {
        return modchipTypeXchanger;
    }

    // Just default to xenium if unknown
    return modchipTypeXenium;
}
