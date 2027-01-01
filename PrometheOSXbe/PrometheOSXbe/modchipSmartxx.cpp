#include "modchipSmartxx.h"
#include "globalDefines.h"

//id     start      end             k
//-------------------------------------
//  0x00  0x1C0000   0x1FFFFF      256  SMARTXX_BANK_BOOTLOADER
//  0x01  0x180000   0x1BFFFF      256  SMARTXX_BANK_SLOT7_256K
//  0x02  0x140000   0x17FFFF      256  SMARTXX_BANK_SLOT6_256K
//  0x03  0x100000   0x13FFFF      256  SMARTXX_BANK_SLOT5_256K
//  0x04  0x0C0000   0x0FFFFF      256  SMARTXX_BANK_SLOT4_256K
//  0x05  0x080000   0x0BFFFF      256  SMARTXX_BANK_SLOT3_256K
//  0x06  0x040000   0x07FFFF      256  SMARTXX_BANK_SLOT2_256K
//  0x07  0x000000   0x03FFFF      256  SMARTXX_BANK_SLOT1_256K

//  0x08  0x000000   0x07FFFF      512  SMARTXX_BANK_SLOT1_512K
//  0x09  0x080000   0x0FFFFF      512  SMARTXX_BANK_SLOT2_512K
//  0x0A  0x100000   0x17FFFF      512  SMARTXX_BANK_SLOT3_512K
//  0x0B  0x000000   0x0FFFFF     1024  SMARTXX_BANK_SLOT1_1024K
//  0x0C  0x200000   0x2FFFFF     1024
//  0x0D  0x300000   0x3FFFFF     1024
//  0x0E  0x200000   0x3FFFFF     2048
//  0x0F  0x200000   0x27FFFF      512  SMARTXX_BANK_PROMETHEOS1
//  0x10  0x280000   0x2FFFFF      512  SMARTXX_BANK_PROMETHEOS2
//  0x11  0x300000   0x37FFFF      512
//  0x12  0x380000   0x3FFFFF      512
//  0x14  0x100000   0x1FFFFF     1024
//  0x17  0x000000   0x1FFFFF     2048
//  0x19  0x000000   0x3FFFFF     4096
//  0x20  0x000000   0x3FFFFF     4096

// #define SMARTXX_BANK_TSOP 0

// Bank1_256k       =  7  0x000000 - 0x03ffff  See Below          Total  262144
// Bank2_256k       =  6  0x040000 - 0x07ffff  Sector Size 65536  Total  262144
// Bank3_256k       =  5  0x080000 - 0x0bffff  Sector Size 65536  Total  262144
// Bank4_256k       =  4  0x0c0000 - 0x0fffff  Sector Size 65536  Total  262144
// Bank5_256k       =  3  0x100000 - 0x13ffff  Sector Size 65536  Total  262144
// Bank6_256k       =  2  0x140000 - 0x17ffff  Sector Size 65536  Total  262144
// Bank7_256k       =  1  0x180000 - 0x1bffff  Sector Size 65536  Total  262144 (not part of a 512/1024)  + has xor

// Bank1_512k       =  8  0x000000 - 0x07ffff  Sector Size 65536  Total  524288
// Bank2_512k       =  9  0x080000 - 0x0fffff  Sector Size 65536  Total  524288
// Bank3_512k       = 10  0x100000 - 0x17ffff  Sector Size 65536  Total  524288 (not part of a 1024)

// Bank1_1024       = 11  0x000000 - 0x0fffff  Sector Size 65536  Total  1048576

// Bank_Bootloader  =  0  0x1c0000 - 0x1fffff  Sector Size 65536  Total  262144  + has xor
// Bank_PrometheOS1 = 15  0x200000 - 0x27ffff  Sector Size 65536  Total  524288
// Bank_PrometheOS2 = 16  0x280000 - 0x2fffff  Sector Size 65536  Total  524288
// Reserved2        = 17  0x300000 - 0x37ffff  Sector Size 65536  Total  524288
// Reserved3        = 18  0x380000 - 0x3fffff  Sector Size 65536  Total  524288

// 0x000000 - 0x00ffff  Sector Size 8192
// 0x010000 - 0x3fffff  Sector Size 65536

namespace {

const smartxxBankDef kBanks[] = {
    {SMARTXX_BANK_SLOT1_256K, 0x000000, 256 * 1024},
    {SMARTXX_BANK_SLOT2_256K, 0x040000, 256 * 1024},
    {SMARTXX_BANK_SLOT3_256K, 0x080000, 256 * 1024},
    {SMARTXX_BANK_SLOT4_256K, 0x0c0000, 256 * 1024},
    {SMARTXX_BANK_SLOT5_256K, 0x100000, 256 * 1024},
    {SMARTXX_BANK_SLOT6_256K, 0x140000, 256 * 1024},
    {SMARTXX_BANK_SLOT7_256K, 0x180000, 256 * 1024},
    {SMARTXX_BANK_SLOT1_512K, 0x000000, 512 * 1024},
    {SMARTXX_BANK_SLOT2_512K, 0x080000, 512 * 1024},
    {SMARTXX_BANK_SLOT3_512K, 0x100000, 512 * 1024},
    {SMARTXX_BANK_SLOT1_1024K, 0x000000, 1024 * 1024},
    {SMARTXX_BANK_BOOTLOADER, 0x1c0000, 256 * 1024},
    {SMARTXX_BANK_PROMETHEOS1, 0x200000, 512 * 1024},
    {SMARTXX_BANK_PROMETHEOS2, 0x280000, 512 * 1024},
    {SMARTXX_BANK_RESERVED1, 0x300000, 512 * 1024},
    {SMARTXX_BANK_RESERVED2, 0x380000, 512 * 1024},
};

const smartxxSlotDef kSlots[] = {
    {0, 1, SMARTXX_BANK_SLOT1_256K},
    {1, 1, SMARTXX_BANK_SLOT2_256K},
    {2, 1, SMARTXX_BANK_SLOT3_256K},
    {3, 1, SMARTXX_BANK_SLOT4_256K},
    {4, 1, SMARTXX_BANK_SLOT5_256K},
    {5, 1, SMARTXX_BANK_SLOT6_256K},
    {6, 1, SMARTXX_BANK_SLOT7_256K},
    {0, 2, SMARTXX_BANK_SLOT1_512K},
    {2, 2, SMARTXX_BANK_SLOT2_512K},
    {4, 2, SMARTXX_BANK_SLOT3_512K},
    {0, 4, SMARTXX_BANK_SLOT1_1024K},
};

const uint8_t kFlashBanks[] = {
    SMARTXX_BANK_SLOT1_256K,
    SMARTXX_BANK_SLOT2_256K,
    SMARTXX_BANK_SLOT3_256K,
    SMARTXX_BANK_SLOT4_256K,
    SMARTXX_BANK_SLOT5_256K,
    SMARTXX_BANK_SLOT6_256K,
    SMARTXX_BANK_SLOT7_256K,
    SMARTXX_BANK_BOOTLOADER,
    SMARTXX_BANK_PROMETHEOS1,
    SMARTXX_BANK_PROMETHEOS2,
    SMARTXX_BANK_RESERVED1,
    SMARTXX_BANK_RESERVED2,
};

const smartxxEraseRange kEraseRanges[] = {
    {0x000000, 0x00ffff, 8192},
    {0x010000, 0x3fffff, 65536},
};

const smartxxChipDef kChip = {"SmartXX", 7, 4 * 1024 * 1024, SMARTXX_BANK_SLOT1_4096K, SMARTXX_BANK_SLOT7_256K,
    SMARTXX_SETTINGS_BANK, SMARTXX_SETTINGS_OFFSET,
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

modchipSmartxx::modchipSmartxx() : modchipSmartxxBase(kChip) {
}

const lcdConfig& modchipSmartxx::getLcdConfig() {
    return kLcdConfig;
}
