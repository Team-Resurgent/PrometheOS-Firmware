#include "modchipXenium.h"
#include "flashWait.h"
#include "crc32.h"
#include "settingsManager.h"
#include "globalDefines.h"
#include "stringUtility.h"

// Header SPI lines (0xEF bits 6 / 5 / 4) when no LCD byte is being sent: CS high (deselected), SCK and MOSI low.
// 0xEF reads bits 5 / 4 back as the header MISO pins, so the SPI bits are never taken from a read. CPLDs that
// drive CS (genuine Xenium, OpenXenium with the header CS output) would otherwise get whatever level HEADER_4 sits at.
static const uint8_t XENIUM_SPI_IDLE = XENIUM_SPI_CS_BIT;

// ---------------------------------------------------------------------------------------------------------
// Xenium banking
// ---------------------------------------------------------------------------------------------------------
// The flash is reached through a window chosen by the banking register XENIUM_REGISTER_BANKING (I/O 0xEF).
// The CPLD drives the upper flash address lines from the bank code, and the LPC address drives the rest.
// So a bank is always a window at a fixed offset and of a fixed size, and setBank() just writes a code.
//
// 0xEF write  bit 7  half select (4MB OpenXenium only, A21 = NOT bit 7), ignored on 2MB boards
//             bit 6  header SCK      bit 5  header CS      bit 4  header MOSI     (see XENIUM_SPI_IDLE)
//             bits 3-0  bank code, see the tables below. 0 turns the modchip off and boots the TSOP.
// 0xEF read   bit 7  as written on 4MB OpenXenium CPLDs. Always 1 on older CPLDs and on a genuine Xenium.
//             bit 6  1 = CPLD has the extra slot windows (codes 0xD-0xF decoded), 0 otherwise
//             bits 5 / 4  header MISO pins (not the SPI bits written above)
//             bits 3-0  bank code as written
//
// Standard 2MB layout (bit 7 clear). Offset is where the window starts, CPLD is A20 A19 A18 (- = from LPC).
//   Code  Name                         Offset               Size   CPLD   Slots
//   0x0   XENIUM_BANK_TSOP             -                    -      -      (modchip off)
//   0x1   XENIUM_BANK_BOOTLOADER       0x180000 - 0x1bffff  256K   110    system
//   0x2   XENIUM_BANK_PROMETHEOS1      0x100000 - 0x17ffff  512K   10-    system
//   0x3   XENIUM_BANK_SLOT1_256K       0x000000 - 0x03ffff  256K   000    0
//   0x4   XENIUM_BANK_SLOT2_256K       0x040000 - 0x07ffff  256K   001    1
//   0x5   XENIUM_BANK_SLOT3_256K       0x080000 - 0x0bffff  256K   010    2
//   0x6   XENIUM_BANK_SLOT4_256K       0x0c0000 - 0x0fffff  256K   011    3
//   0x7   XENIUM_BANK_SLOT1_512K       0x000000 - 0x07ffff  512K   00-    0-1
//   0x8   XENIUM_BANK_SLOT2_512K       0x080000 - 0x0fffff  512K   01-    2-3
//   0x9   XENIUM_BANK_SLOT1_1024K      0x000000 - 0x0fffff  1MB    0--    0-3
//   0xA   XENIUM_BANK_PROMETHEOS2      0x1c0000 - 0x1fffff  256K   111    system (recovery bank, see below)
//   0xB   -                            not decoded
//   0xC   XENIUM_BANK_UPPER_1024K      0x100000 - 0x1fffff  1MB    1--    extended half only
//   0xD   XENIUM_BANK_UPPER_256K_A     0x100000 - 0x13ffff  256K   100    extended half only, slot windows
//   0xE   XENIUM_BANK_UPPER_256K_B     0x140000 - 0x17ffff  256K   101    extended half only, slot windows
//   0xF   XENIUM_BANK_UPPER_512K_B     0x180000 - 0x1fffff  512K   11-    extended half only, slot windows
// Codes 0xC-0xF would overlap PrometheOS and its bootloader in the standard half, so they are only used
// with bit 7 set.
//
// Bank 0xA (0x1c0000 - 0x1fffff) on a 2MB top boot chip:
//   0x1c0000 - 0x1effff  Sector Size 65536
//   0x1f0000 - 0x1f7fff  Sector Size 32768
//   0x1f8000 - 0x1fbfff  Sector Size 8192
//   0x1fc000 - 0x1fffff  Sector Size 16384
// On the 4MB top boot chip (MX29LV320ET) 0x1f0000 - 0x1fffff (chip 0x3f0000) is eight 8192 byte sectors.
//   0x1c0000 - 0x1dffff  Total 131072 (Protected - Installer Logo (IOpen Xenium))
//   0x1e0000 - 0x1f7fff  Total 98304  (PrometheOS Continued)
//   0x1f8000 - 0x1f9fff  Total 8192   (Settings, XENIUM_SETTINGS_OFFSET, kept on update)
//   0x1fa000 - 0x1fbfff  Total 8192   (XENIUM_INSTALLER_LOGO_OFFSET)
//   0x1fc000 - 0x1fffff  Total 16384  (Spare)
//
// 4MB OpenXenium (MX29LV320ET top boot, A21 driven by CPLD pin P8)
// A21 = NOT bank bit 7, so the standard 2MB layout above lives in the upper half of the chip
// unchanged and stock firmware still sees a 2MB Xenium. Offsets in this file (and in full flash
// backups / restores) are the software view: the extra 2MB in the lower half of the chip appears at
// 0x200000 - 0x3fffff, and a bank code with bit 7 set (0x80 + code) maps to the code's standard
// offset + 0x200000. Chip offset = software offset XOR 0x200000. 64K sectors throughout.
//
//   Software view                       Physical chip
//   0x000000  slots 0-3      (1MB)      0x000000  extended slots 4-7     (bit 7 = 1)
//   0x100000  PrometheOS / boot / 0xA   0x100000  extended slots 8-11    (bit 7 = 1)
//   0x200000  slots 4-7      (1MB)      0x200000  standard slots 0-3     (bit 7 = 0)
//   0x300000  slots 8-11     (1MB)      0x300000  PrometheOS / boot / 0xA
//
//   Code  Offset               Size   Slots   Needs
//   0x83  0x200000 - 0x23ffff  256K   4       4MB CPLD    (slots 4-7 use the slot 0-3 codes + 0x80)
//   0x84  0x240000 - 0x27ffff  256K   5       4MB CPLD
//   0x85  0x280000 - 0x2bffff  256K   6       4MB CPLD
//   0x86  0x2c0000 - 0x2fffff  256K   7       4MB CPLD
//   0x87  0x200000 - 0x27ffff  512K   4-5     4MB CPLD
//   0x88  0x280000 - 0x2fffff  512K   6-7     4MB CPLD
//   0x89  0x200000 - 0x2fffff  1MB    4-7     4MB CPLD
//   0x8d  0x300000 - 0x33ffff  256K   8       windows     (slots 8-11 use the system codes + 0x80)
//   0x8e  0x340000 - 0x37ffff  256K   9       windows
//   0x82  0x300000 - 0x37ffff  512K   8-9     4MB CPLD
//   0x81  0x380000 - 0x3bffff  256K   10      4MB CPLD
//   0x8a  0x3c0000 - 0x3fffff  256K   11      4MB CPLD
//   0x8f  0x380000 - 0x3fffff  512K   10-11   windows
//   0x8c  0x300000 - 0x3fffff  1MB    8-11    4MB CPLD
// Without the slot windows a lone 256K bank at slot 8 or 9 has no code. tryPrepareBank() then mirrors the
// image up to fill a bank that fits (e.g. 256K into 0x82) and keeps the original size in imageSlots.
//
// 8MB OpenXenium (MX29LV640 top boot, A22 on CPLD pin P6)
// The upper 4MB (A22 high) is the 4MB layout above. The lower 4MB is slots 12-27 at software offset
// 0x400000, using the same codes with A22 low. Chip offset = software offset XOR 0x600000.
//
// Detection (see detect4mb()): 4MB needs both the CPLD (bank 0x01 written, 0xEF bit 7 reads back 0)
// and a known 32Mbit TOP boot flash id. The slot windows are then read from 0xEF bit 6 (detectExtWindowsCpld()).
//
// Where this lives in the code:
//   getBaseBankSize() / getBaseBankMemOffset()  code -> size / offset, the tables above (bit 7 ignored)
//   getBankSize() / getBankMemOffset()          refuse codes the board lacks, add 0x200000 for bit 7
//   getBankFromIdAndSlots() / isValidSlot()     slot id + size in slots -> bank code, for the allocator
//   getFlashBank*()                             banks that tile the whole flash, for backup / restore
//   setBank()                                   writes 0xEF and re-writes until it reads back (dropped writes)
//   launchBank()                                selects the bank and reboots into it
// ---------------------------------------------------------------------------------------------------------

modchipXenium::modchipXenium(uint8_t flashMb) {
    InitializeCriticalSection(&mMutex);
    uint8_t bank = XENIUM_BANK_BOOTLOADER;
    displaySPI2PARXenium::getInstance()->setBankValue(bank);
    // The SPI bits start idle rather than read back (see XENIUM_SPI_IDLE). Bit 6 was always 0 on read
    // and on CPLDs with the extra slot windows says codes 0x0D - 0x0F exist, so it is not SCK either.
    displaySPI2PARXenium::getInstance()->setSpiValue(XENIUM_SPI_IDLE);
    mIs4mb = flashMb >= 4;
    mIs8mb = flashMb >= 8;
    mLedColor = LED_COLOR_OFF;
    mHasExtWindows = mIs4mb && detectExtWindowsCpld();
    // A22 survives LPC_RST
    if (mIs8mb) {
        selectLower4mb(false);
    }
}

void modchipXenium::setLedColor(uint8_t ledColor) {
    mLedColor = ledColor;
    outputByte(XENIUM_REGISTER_LED, ledColor);
}

char* modchipXenium::getName() {
    return strdup(mIs8mb ? "Xenium 8MB" : mIs4mb ? "Xenium 4MB" : "Xenium");
}

uint32_t modchipXenium::getSlotCount() {
    return mIs8mb ? 28 : mIs4mb ? 12 : 4;
}

uint32_t modchipXenium::getFlashSize(bool recovery) {
    return recovery ? 0 : ((mIs8mb ? 8 : mIs4mb ? 4 : 2) * 1024 * 1024);
}

void modchipXenium::disableRecovery() {
}

bool modchipXenium::isValidBankSize(uint32_t size) {
    return size == (256 * 1024) || size == (512 * 1024) || size == (1024 * 1024);
}

bool modchipXenium::isValidFlashSize(bool recovery, uint32_t size) {
    // A bigger chip still accepts a smaller layout's image, an update then leaves the extended regions alone.
    if (recovery == false && mIs4mb && size == (2 * 1024 * 1024)) {
        return true;
    }
    if (recovery == false && mIs8mb && size == (4 * 1024 * 1024)) {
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
    case XENIUM_BANK_UPPER_256K_A:
    case XENIUM_BANK_UPPER_256K_B:
        return 256 * 1024;
    case XENIUM_BANK_PROMETHEOS1:
    case XENIUM_BANK_SLOT1_512K:
    case XENIUM_BANK_SLOT2_512K:
    case XENIUM_BANK_UPPER_512K_B:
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
    case XENIUM_BANK_UPPER_256K_A:
        return 0x100000;
    case XENIUM_BANK_UPPER_256K_B:
        return 0x140000;
    case XENIUM_BANK_BOOTLOADER:
    case XENIUM_BANK_UPPER_512K_B:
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
    if ((bank & XENIUM_BANK_LOW_FLAG) != 0 && mIs8mb == false) {
        return 0;
    }
    uint8_t code = bank & 0x0f;
    if ((code == XENIUM_BANK_UPPER_256K_A || code == XENIUM_BANK_UPPER_256K_B || code == XENIUM_BANK_UPPER_512K_B) &&
        mHasExtWindows == false) {
        return 0;
    }
    return getBaseBankSize(bank & 0x0f);
}

uint32_t modchipXenium::getBankMemOffset(uint8_t bank) {
    uint32_t extOffset = (bank & XENIUM_BANK_EXT_FLAG) != 0 ? 0x200000 : 0;
    if ((bank & XENIUM_BANK_LOW_FLAG) != 0) {
        extOffset += 0x400000;
    }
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
    // Slots 12-27: the lower 4MB of an 8MB chip. Nothing of PrometheOS lives there, so both halves take every
    // aligned bank size: per 2MB, its first 1MB uses the user bank codes and its second 1MB the system ones.
    if (id >= 12) {
        if (mIs8mb == false || id >= 28) {
            return 0;
        }
        uint8_t slot = id - 12;
        uint8_t half = XENIUM_BANK_LOW_FLAG | ((slot >= 8) ? XENIUM_BANK_EXT_FLAG : 0);
        uint8_t inHalf = slot % 8;
        uint8_t code = 0;
        if (inHalf < 4) {
            code = getBankFromIdAndSlots(inHalf, slots);
        } else if (slots == 4 && inHalf == 4) {
            code = XENIUM_BANK_UPPER_1024K;
        } else if (slots == 2 && inHalf == 4) {
            code = XENIUM_BANK_PROMETHEOS1;
        } else if (slots == 2 && inHalf == 6 && mHasExtWindows) {
            code = XENIUM_BANK_UPPER_512K_B;
        } else if (slots == 1) {
            const uint8_t codes[] = {XENIUM_BANK_UPPER_256K_A, XENIUM_BANK_UPPER_256K_B, XENIUM_BANK_BOOTLOADER, XENIUM_BANK_PROMETHEOS2};
            code = (inHalf < 6 && mHasExtWindows == false) ? 0 : codes[inHalf - 4];
        }
        return code == 0 ? 0 : (uint8_t)(half | code);
    }
    // Slots 4-7: the extra 2MB's first 1MB, same bank codes as slots 0-3 with bit 7 set.
    if (id < 8) {
        uint8_t bank = getBankFromIdAndSlots(id - 4, slots);
        return bank == 0 ? 0 : (uint8_t)(XENIUM_BANK_EXT_FLAG | bank);
    }
    // Slots 8-11: the extra 2MB's second 1MB, reached through the system bank codes.
    // A lone 256K bank at slot 8 or 9, or 512K at slots 10-11, needs the CPLD slot windows (codes 0x0D - 0x0F).
    if (id == 8 && slots == 1 && mHasExtWindows) {
        return XENIUM_BANK_EXT_SLOT5_256K;
    }
    if (id == 9 && slots == 1 && mHasExtWindows) {
        return XENIUM_BANK_EXT_SLOT6_256K;
    }
    if (id == 8 && slots == 2) {
        return XENIUM_BANK_EXT_SLOT3_512K;
    }
    if (id == 10 && slots == 2 && mHasExtWindows) {
        return XENIUM_BANK_EXT_SLOT4_512K;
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
    // both take any aligned bank size. Slots 8-11 can only hold a 256K bank at 8 or 9, or a 512K bank
    // at 10-11, with the CPLD slot windows.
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
        if (!(isUpdate && isSettingsMemOffset(currentOffset)) && isEraseMemOffset(currentOffset) && !isUnchanged(offset)) {
            if (!sectorErase(offset)) {
                break;
            }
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
        if (isUnchanged(i)) {
            continue;
        }
        if ((isUpdate && isSettingsMemOffset(memOffset + startOffset + i)) || isProtectedMemOffset(memOffset + startOffset + i) == true) {
            continue;
        }
        uint8_t value = (uint8_t)dataContainer->data[i];
        lpcMemMap[0xAAAA] = 0xAA;
        lpcMemMap[0x5555] = 0x55;
        lpcMemMap[0xAAAA] = 0xA0;
        lpcMemMap[i] = value;
        if (!flashWait::programmed(&lpcMemMap[i], value)) {
            break;
        }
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
    return recovery ? 0 : (mIs8mb ? 13 : mIs4mb ? 9 : 7);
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
        XENIUM_BANK_LOW_FLAG | XENIUM_BANK_SLOT1_1024K, // 8MB: lower 4MB
        XENIUM_BANK_LOW_FLAG | XENIUM_BANK_UPPER_1024K,
        XENIUM_BANK_LOW_FLAG | XENIUM_BANK_EXT_SLOT1_1024K,
        XENIUM_BANK_LOW_FLAG | XENIUM_BANK_EXT_SLOT2_1024K,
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
        bankTypeUser,
        bankTypeUser,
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
    uint32_t checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), SETTINGS_BASE_SIZE - sizeof(uint32_t));

    setBank(XENIUM_BANK_BOOTLOADER);

    if (getSlotCount() <= BASE_SLOTS ||
        settings.extChecksum != crc32::calculate((uint8_t*)settings.extBanks, sizeof(settings.extBanks))) {
        memset(settings.extBanks, 0, sizeof(settings.extBanks));
    }

    if (checksum != settings.checksum) {
        settingsManager::initSettings();
        settingsManager::saveSettings();
    }

    setLedColor(settingsManager::getLedColor());
}

void modchipXenium::saveSettings(settingsState& settings) {
    setBank(XENIUM_SETTINGS_BANK);

    settings.checksum = crc32::calculate(((uint8_t*)&settings) + sizeof(uint32_t), SETTINGS_BASE_SIZE - sizeof(uint32_t));
    settings.extChecksum = crc32::calculate((uint8_t*)settings.extBanks, sizeof(settings.extBanks));
    const uint32_t saveSize = getSlotCount() > BASE_SLOTS ? sizeof(settings) : SETTINGS_BASE_SIZE;
    utils::dataContainer* settingsData = new utils::dataContainer((char*)&settings, saveSize, saveSize);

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
        if (!flashWait::programmed(&lpcMemMap[XENIUM_SETTINGS_OFFSET + i], value)) {
            break;
        }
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
    if (mIs8mb) {
        selectLower4mb((bank & XENIUM_BANK_LOW_FLAG) != 0);
        bank &= (uint8_t)~XENIUM_BANK_LOW_FLAG; // not part of the 0xEF code, and the LCD driver re-writes this value
    }
    displaySPI2PARXenium::getInstance()->setBankValue(bank);
    uint8_t spi = displaySPI2PARXenium::getInstance()->getSpiValue();
    outputByte(XENIUM_REGISTER_BANKING, (spi | bank));
    // OpenXenium CPLDs have been seen to drop a bank write (4MB bring up: two in a row at boot),
    // which leaves the flash window on the previous bank, so a following erase / write would hit
    // the wrong bank. Read the bank back and write it again until it sticks. Bit 7 only reads
    // back on 4MB CPLDs, older ones always read it as 1.
    uint8_t mask = mIs4mb ? (XENIUM_BANK_EXT_FLAG | 0x0f) : 0x0f;
    for (int retry = 0; retry < 5; retry++) {
        if ((inputByte(XENIUM_REGISTER_BANKING) & mask) == (bank & mask)) {
            break;
        }
        utils::debugPrint("Xenium bank write %02X dropped, retrying\n", bank);
        outputByte(XENIUM_REGISTER_BANKING, (spi | bank));
    }
    LeaveCriticalSection(&mMutex);
}

// Drives A22, read back on 0xEE bit 7 and retried like a bank write
void modchipXenium::selectLower4mb(bool lower) {
    uint8_t value = (uint8_t)(XENIUM_LED_A22_KEY | (lower ? XENIUM_LED_A22_LOWER : 0) | (mLedColor & 0x07));
    outputByte(XENIUM_REGISTER_LED, value);
    for (int retry = 0; retry < 5; retry++) {
        if (((inputByte(XENIUM_REGISTER_LED) & XENIUM_LED_A22_READ_BIT) != 0) == lower) {
            break;
        }
        utils::debugPrint("Xenium A22 write %02X dropped, retrying\n", value);
        outputByte(XENIUM_REGISTER_LED, value);
    }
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
        // 8MB (MX29LV640D T): the same top 64K (chip 0x7f0000) is the only place with 8K sectors.
        if (memOffset <= (mIs8mb ? 0x7fffffu : 0x3fffffu)) {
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
    if (memOffset >= 0x1f8000 && memOffset <= 0x1f9fff) {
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
    // Must match XENIUM_SETTINGS_OFFSET (0x1f8000), so a PrometheOS update keeps the bank list.
    if (memOffset >= 0x1f8000 && memOffset <= 0x1f9fff) {
        return true;
    }
    return false;
}

// The CPLD check goes first, it also selects the bootloader bank so the flash id comes from the Xenium.
bool modchipXenium::detect4mb() {
    return detect4mbCpld() && detect4mbFlash();
}

// Selects the bootloader bank with bit 7 clear and reads 0xEF back into value. True if it reads back as
// written, which only 4MB CPLDs do. The CPLD can miss an LPC cycle: the first 0xEF read after an XBE is
// launched has been seen to return 0xFF, and bank writes have been dropped. So one bad answer proves
// nothing, only give up after several.
bool modchipXenium::selectBootloaderBank(uint8_t& value) {
    for (int retry = 0; retry < 5; retry++) {
        outputByte(XENIUM_REGISTER_BANKING, (uint8_t)(XENIUM_SPI_IDLE | XENIUM_BANK_BOOTLOADER));
        value = inputByte(XENIUM_REGISTER_BANKING);
        if ((value & (XENIUM_BANK_EXT_FLAG | 0x0f)) == XENIUM_BANK_BOOTLOADER) {
            return true;
        }
    }
    return false;
}

// 4MB OpenXenium CPLDs read 0xEF bit 7 back as written (A21 select). Older CPLDs, and genuine
// Xeniums with the recovery switch off, always read it as 1. Selecting the bootloader bank with
// bit 7 clear is what PrometheOS runs in anyway, so this changes nothing on any CPLD.
bool modchipXenium::detect4mbCpld() {
    uint8_t value = 0;
    bool result = selectBootloaderBank(value);
    utils::debugPrint("Xenium CPLD 4MB support %s\n", result ? "yes" : "no");
    return result;
}

// CPLDs with the extra slot windows (codes 0x0D - 0x0F) read 0xEF bit 6 as 1, earlier ones as 0. Only
// trusted from a read that also passes the 4MB test, nothing is known about bit 6 on a genuine Xenium
// and a missed read (0xFF) has it set.
bool modchipXenium::detectExtWindowsCpld() {
    uint8_t value = 0;
    bool result = selectBootloaderBank(value) && (value & XENIUM_CPLD_EXT_WINDOWS_BIT) != 0;
    utils::debugPrint("Xenium CPLD extra slot windows (0x0D - 0x0F) %s\n", result ? "yes" : "no");
    return result;
}

// Identifies the flash by its JEDEC manufacturer / device id (byte mode, id at 0x00 / 0x02).
// Only 32Mbit TOP boot chips count: the 4MB erase map expects the small sectors at the top of the
// chip, where the standard layout's settings live. Bottom boot parts (MX29LV320EB 0xA8,
// AM29LV320DB 0xF9, M29W320DB 0xCB) have their small sectors at the start of the extra 2MB instead.
// A 4MB chip only works with the A21 OpenXenium CPLD, see detect4mbCpld().
bool modchipXenium::detect4mbFlash() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint8_t manuf = 0;
    uint8_t devid = 0;
    readXeniumFlashIds(lpcMemMap, manuf, devid);

    bool result = (manuf == 0xC2 && devid == 0xA7) || // Macronix MX29LV320T / MX29LV320ET
                  (manuf == 0x01 && devid == 0xF6) || // AMD / Spansion AM29LV320DT, S29AL032D (top)
                  (manuf == 0x04 && devid == 0xF6) || // Fujitsu MBM29LV320TE
                  (manuf == 0x20 && devid == 0xCA);   // ST / Numonyx M29W320DT
    utils::debugPrint("Xenium flash id %02X:%02X, 4MB top boot %s\n", manuf, devid, result ? "yes" : "no");
    return result;
}

bool modchipXenium::detect8mb() {
    return detect4mbCpld() && detect8mbCpld() && detect8mbFlash();
}

// The A22 CPLD reads 0xEE bit 7 back. Call after detect4mbCpld().
bool modchipXenium::detect8mbCpld() {
    bool result = false;
    for (int retry = 0; retry < 5 && result == false; retry++) {
        outputByte(XENIUM_REGISTER_LED, XENIUM_LED_A22_KEY | XENIUM_LED_A22_LOWER | LED_COLOR_RED);
        uint8_t lower = inputByte(XENIUM_REGISTER_LED);
        outputByte(XENIUM_REGISTER_LED, XENIUM_LED_A22_KEY | LED_COLOR_RED);
        uint8_t upper = inputByte(XENIUM_REGISTER_LED);
        result = lower == 0xD5 && upper == 0x55;
    }
    utils::debugPrint("Xenium CPLD 8MB support %s\n", result ? "yes" : "no");
    return result;
}

// 64Mbit top boot, byte mode. Id from the MX29LV640D T/B datasheet.
bool modchipXenium::detect8mbFlash() {
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;

    uint8_t manuf = 0;
    uint8_t devid = 0;
    readXeniumFlashIds(lpcMemMap, manuf, devid);

    bool result = manuf == 0xC2 && devid == 0xC9; // Macronix MX29LV640DT / ET
    utils::debugPrint("Xenium flash id %02X:%02X, 8MB top boot %s\n", manuf, devid, result ? "yes" : "no");
    return result;
}

bool modchipXenium::sectorErase(uint32_t offset) {
    if (isProtectedMemOffset(offset)) {
        return true;
    }
    volatile uint8_t* lpcMemMap = (volatile uint8_t*)LPC_MEMORY_BASE;
    lpcMemMap[0xAAAA] = 0xAA;
    lpcMemMap[0x5555] = 0x55;
    lpcMemMap[0xAAAA] = 0x80;
    lpcMemMap[0xAAAA] = 0xAA;
    lpcMemMap[0x5555] = 0x55;
    lpcMemMap[offset] = 0x30;
    const bool done = flashWait::erased(&lpcMemMap[0]);
    lpcMemMap[0] = 0xF0;
    return done;
}
