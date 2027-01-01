#include "modchipSmartxxOpx.h"
#include "globalDefines.h"

//Pattern repeats every 0x40 banks

//id     start      end             k   mapping
//------------------------------------------------------
//  0x00  0x1C0000   0x1FFFFF      256  Bank_Bootloader + has xor
//  0x01  0x180000   0x1BFFFF      256  PrometheOS3 + has xor
//  0x02  0x140000   0x17FFFF      256  PrometheOS2
//  0x03  0x100000   0x13FFFF      256  Settings + PrometheOS1
//  0x04  0x0C0000   0x0FFFFF      256  Bank4_256k
//  0x05  0x080000   0x0BFFFF      256  Bank3_256k
//  0x06  0x040000   0x07FFFF      256  Bank2_256k
//  0x07  0x000000   0x03FFFF      256  Bank1_256k
//  0x08  0x000000   0x07FFFF      512  Bank1_512k
//  0x09  0x080000   0x0FFFFF      512  Bank2_512k
//  0x0A  0x100000   0x17FFFF      512
//  0x0B  0x000000   0x0FFFFF     1024  Bank1_1024k
//  0x20  0x000000   0x1FFFFF     2048

//  Repates evert 0x40, missing are 0x1C0000 - 0x1FFFFF

//  0x000000 - 0x00FFFF  Sector Size 8192
//  0x200000 - 0x3FFFFF  Sector Size 65536

//  0x190000 - 0x1BFFFF  Xor'ed with 0xD7
//  0x1D0000 - 0x1FFFFF  Xor'ed with 0xD7

//  0x100000 - 0x10FFFF  Settings

namespace {

const smartxxBankDef kBanks[] = {
    {SMARTXXOPX_BANK_SLOT1_256K, 0x000000, 256 * 1024},
    {SMARTXXOPX_BANK_SLOT2_256K, 0x040000, 256 * 1024},
    {SMARTXXOPX_BANK_SLOT3_256K, 0x080000, 256 * 1024},
    {SMARTXXOPX_BANK_SLOT4_256K, 0x0c0000, 256 * 1024},
    {SMARTXXOPX_BANK_SLOT1_512K, 0x000000, 512 * 1024},
    {SMARTXXOPX_BANK_SLOT2_512K, 0x080000, 512 * 1024},
    {SMARTXXOPX_BANK_SLOT1_1024K, 0x000000, 1024 * 1024},
    {SMARTXXOPX_BANK_PROMETHEOS1, 0x100000, 256 * 1024},
    {SMARTXXOPX_BANK_PROMETHEOS2, 0x140000, 256 * 1024},
    {SMARTXXOPX_BANK_PROMETHEOS3, 0x180000, 256 * 1024},
    {SMARTXXOPX_BANK_BOOTLOADER, 0x1c0000, 256 * 1024},
};

const smartxxSlotDef kSlots[] = {
    {0, 1, SMARTXXOPX_BANK_SLOT1_256K},
    {1, 1, SMARTXXOPX_BANK_SLOT2_256K},
    {2, 1, SMARTXXOPX_BANK_SLOT3_256K},
    {3, 1, SMARTXXOPX_BANK_SLOT4_256K},
    {0, 2, SMARTXXOPX_BANK_SLOT1_512K},
    {2, 2, SMARTXXOPX_BANK_SLOT2_512K},
    {0, 4, SMARTXXOPX_BANK_SLOT1_1024K},
};

const uint8_t kFlashBanks[] = {
    SMARTXXOPX_BANK_SLOT1_256K,
    SMARTXXOPX_BANK_SLOT2_256K,
    SMARTXXOPX_BANK_SLOT3_256K,
    SMARTXXOPX_BANK_SLOT4_256K,
    SMARTXXOPX_BANK_PROMETHEOS1,
    SMARTXXOPX_BANK_PROMETHEOS2,
    SMARTXXOPX_BANK_PROMETHEOS3,
    SMARTXXOPX_BANK_BOOTLOADER,
};

const smartxxEraseRange kEraseRanges[] = {
    {0x000000, 0x003fff, 16384},
    {0x004000, 0x007fff, 8192},
    {0x008000, 0x00ffff, 32768},
    {0x010000, 0x1fffff, 65536},
};

const smartxxChipDef kChip = {"SmartXX", 4, 2 * 1024 * 1024, SMARTXXOPX_BANK_SLOT1_2048K, SMARTXXOPX_BANK_PROMETHEOS3,
    SMARTXXOPX_SETTINGS_BANK, SMARTXXOPX_SETTINGS_OFFSET,
    kBanks, sizeof(kBanks) / sizeof(kBanks[0]), kSlots, sizeof(kSlots) / sizeof(kSlots[0]),
    kFlashBanks, sizeof(kFlashBanks), kEraseRanges, sizeof(kEraseRanges) / sizeof(kEraseRanges[0])};

const displayVariant kLcdModels1[] = {displayVariantHD44780Smartxx, displayVariantSPI2PARSmartxx};
const displayVariant kLcdModels2[] = {displayVariantHD44780LPC, displayVariantLCDXXXXLPC};
const lcdModeDef kLcdModes[] = {
    {"Smartxx", 2, kLcdModels1},
    {"SMBUS", 2, kLcdModels2},
};
const lcdConfig kLcdConfig = {true, true, false, 3, kLcdModes};

} // namespace

modchipSmartxxOpx::modchipSmartxxOpx() : modchipSmartxxBase(kChip) {
}

const lcdConfig& modchipSmartxxOpx::getLcdConfig() {
    return kLcdConfig;
}
