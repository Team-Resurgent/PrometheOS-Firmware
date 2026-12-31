#ifndef TOOLS

#include "ramTest.h"
#include "utils.h"
#include "xboxinternals.h"

#include <stdlib.h>
#include <string.h>

namespace {
const unsigned pciRamTop = 0x80000084;
volatile unsigned* const nvMemCfg = (volatile unsigned*)0xFD100200;
volatile unsigned* const nvMemGeometry = (volatile unsigned*)0xFD100204;
const unsigned geometry256Mbit = 0x11449010;
const unsigned rankBit = 0x100;
const unsigned top64 = 0x03FFFFFF, top128 = 0x07FFFFFF, top256 = 0x0FFFFFFF;

const unsigned mbBytes = 0x100000;
const unsigned pageBytes = 4096;
const unsigned noAddress = 0xFFFFFFFF;
const unsigned guardBytes = 0x10000;
const unsigned guardFill = 0x5EED0000;
const unsigned earlyFailWords = 256; // quick test: give up on a chip
const unsigned holdMB = 16;
const unsigned holdMs = 500;
const unsigned lowBlockBytes = 16 * 1024;
const unsigned lowStepBlocks = mbBytes / lowBlockBytes;
const unsigned lowStride = 2477;                 // odd, so every block is visited once in a spread out order
const unsigned heldMax = 32768;                  // 128 MB of pages
const unsigned keepFreeBytes = 8 * 1024 * 1024; // left for the rest of PrometheOS

ramTest::Result sResult;
bool sActive = false;
bool sRankOn = false;
unsigned sOldTop = 0;
unsigned sOldConfig = 0;
unsigned sTestTop = top128;
unsigned* sGuardBuffer = NULL;
volatile unsigned* sGuardWindow = NULL;

unsigned sLowTried = 0;
unsigned sContigTop = 0; // end of the highest contiguous block
bool sClaimed = false;
void** sHeld = NULL;
unsigned sHeldCount = 0;

struct Pattern {
    unsigned value;
    unsigned alternate; // flipped on every other word
};
const Pattern patterns[] = {{0x00000000, 0}, {0x55555555, 0}, {0x33333333, 0}, {0x0F0F0F0F, 0}, {0x00FF00FF, 0},
    {0x0000FFFF, 0}, {0x55555555, 0xFFFFFFFF}};

inline unsigned irqSave() {
    unsigned flags;
    __asm__ __volatile__("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

inline void irqRestore(unsigned flags) {
    __asm__ __volatile__("pushl %0; popfl" : : "r"(flags) : "memory", "cc");
}

inline void flushCache() {
    __asm__ __volatile__("wbinvd" ::: "memory");
}

void outd(unsigned short port, unsigned value) {
    __asm__ __volatile__("outl %0, %w1" : : "a"(value), "Nd"(port));
}

void setRamConfig(unsigned top, unsigned config) {
    const unsigned flags = irqSave();
    outd(0xCF8, pciRamTop);
    outd(0xCFC, top);
    *nvMemCfg = config;
    (void)*nvMemCfg;
    flushCache();
    for (volatile int i = 0; i < 20000; i = i + 1) { // settle
        __asm__ __volatile__("pause");
    }
    irqRestore(flags);
}

// The GPU must be idle whenever the rank changes, and nothing may be drawn while it is on
void setRank(bool on) {
    if (sRankOn == on) {
        return;
    }
    D3DDevice::BlockUntilIdle();
    if (on) {
        setRamConfig(sTestTop, sOldConfig | rankBit);
    } else {
        setRamConfig(sOldTop, sOldConfig);
    }
    sRankOn = on;
}

volatile unsigned* map(unsigned phys, unsigned size) {
    return (volatile unsigned*)MmMapIoSpace(phys, size, PAGE_READWRITE | PAGE_NOCACHE);
}

void unmap(volatile unsigned* address, unsigned size) {
    if (address != NULL) {
        MmUnmapIoSpace((PVOID)address, size);
    }
}

unsigned hash32(unsigned i, unsigned pass) {
    unsigned value = (i * 2654435761u) ^ 0xA5A5C3C3;
    value ^= value >> 15;
    return pass != 0 ? ~value : value;
}

void recordBad(unsigned phys, uint32_t* bad, uint32_t* first) {
    const unsigned chip = (phys >> 4) & 3;
    if (first[chip] == noAddress) {
        first[chip] = phys;
    }
    bad[chip]++;
}

// Word index of the m'th word to test. lane < 0 tests every word, otherwise only that chip's 16 byte groups.
inline unsigned laneIndex(unsigned m, int lane) {
    return lane < 0 ? m : ((m >> 2) << 4) + ((unsigned)lane << 2) + (m & 3);
}

// Moving inversion: fill, check and invert going up, check and invert going down, check
void testPattern(volatile unsigned* memory, unsigned physBase, unsigned words, const Pattern& pattern, int lane,
    uint32_t* bad, uint32_t* first) {
    const unsigned flags = irqSave();
    for (unsigned m = 0; m < words; m++) {
        const unsigned i = laneIndex(m, lane);
        memory[i] = pattern.value ^ ((i & 1) ? pattern.alternate : 0);
    }
    for (unsigned m = 0; m < words; m++) {
        const unsigned i = laneIndex(m, lane);
        const unsigned value = pattern.value ^ ((i & 1) ? pattern.alternate : 0);
        if (memory[i] != value) {
            recordBad(physBase + i * 4, bad, first);
        }
        memory[i] = ~value;
    }
    for (unsigned m = words; m-- > 0;) {
        const unsigned i = laneIndex(m, lane);
        const unsigned value = pattern.value ^ ((i & 1) ? pattern.alternate : 0);
        if (memory[i] != ~value) {
            recordBad(physBase + i * 4, bad, first);
        }
        memory[i] = value;
    }
    for (unsigned m = 0; m < words; m++) {
        const unsigned i = laneIndex(m, lane);
        if (memory[i] != (pattern.value ^ ((i & 1) ? pattern.alternate : 0))) {
            recordBad(physBase + i * 4, bad, first);
        }
    }
    irqRestore(flags);
}

// Address based data and its inverse, then the patterns for the extended test
void testBlock(volatile unsigned* memory, unsigned physBase, unsigned bytes, int lane, uint32_t* bad, uint32_t* first) {
    const unsigned words = lane < 0 ? bytes / 4 : bytes / 16;
    const unsigned base = physBase / 4;
    const unsigned flags = irqSave();
    for (unsigned pass = 0; pass < 2; pass++) {
        for (unsigned m = 0; m < words; m++) {
            const unsigned i = laneIndex(m, lane);
            memory[i] = hash32(base + i, pass);
        }
        for (unsigned m = 0; m < words; m++) {
            const unsigned i = laneIndex(m, lane);
            if (memory[i] != hash32(base + i, pass)) {
                recordBad(physBase + i * 4, bad, first);
            }
        }
    }
    irqRestore(flags);

    if (sResult.thorough) {
        for (unsigned k = 0; k < sizeof(patterns) / sizeof(patterns[0]); k++) {
            testPattern(memory, physBase, words, patterns[k], lane, bad, first);
        }
    }
}

// Writes a tag at the start and at each start + 2^k, then reads them all back. A bad address line overwrites one.
void addressTest() {
    const unsigned base = sResult.startMB * mbBytes;
    const unsigned size = sResult.rangeMB * mbBytes;

    unsigned offset[28];
    unsigned bit[28];
    volatile unsigned* page[28];
    int count = 1;
    offset[0] = 0;
    bit[0] = 31;
    for (unsigned k = 2; (1u << k) < size && count < 28; k++) {
        offset[count] = 1u << k;
        bit[count] = k;
        count++;
    }

    for (int i = 0; i < count; i++) {
        page[i] = map(base + (offset[i] & ~(pageBytes - 1)), pageBytes);
        if (page[i] == NULL) {
            sResult.mapFailures++;
        }
    }

    setRank(true);
    const unsigned flags = irqSave();
    for (int i = 0; i < count; i++) {
        if (page[i] != NULL) {
            page[i][(offset[i] & (pageBytes - 1)) / 4] = hash32(0xADD00000 + i, 0);
        }
    }
    for (int i = 0; i < count; i++) {
        if (page[i] != NULL && page[i][(offset[i] & (pageBytes - 1)) / 4] != hash32(0xADD00000 + i, 0)) {
            sResult.addrBadMask |= 1u << bit[i];
        }
    }
    irqRestore(flags);
    setRank(false);

    for (int i = 0; i < count; i++) {
        unmap(page[i], pageBytes);
    }
    sResult.addrDone = true;
}

// Fill 16 MB, wait, check, then the same inverted
void holdTest() {
    const unsigned start = (sResult.startMB + sResult.holdDone * holdMB) * mbBytes;
    const unsigned words = mbBytes / 4;
    volatile unsigned* memory[holdMB];
    for (unsigned j = 0; j < holdMB; j++) {
        memory[j] = map(start + j * mbBytes, mbBytes);
        if (memory[j] == NULL) {
            sResult.mapFailures++;
        }
    }

    setRank(true);
    for (unsigned pass = 0; pass < 2; pass++) {
        const unsigned flags = irqSave();
        for (unsigned j = 0; j < holdMB; j++) {
            const unsigned base = (start + j * mbBytes) / 4;
            for (unsigned i = 0; memory[j] != NULL && i < words; i++) {
                memory[j][i] = hash32(base + i, pass);
            }
        }
        for (unsigned ms = 0; ms < holdMs; ms++) {
            KeStallExecutionProcessor(1000);
        }
        for (unsigned j = 0; j < holdMB; j++) {
            const unsigned base = (start + j * mbBytes) / 4;
            for (unsigned i = 0; memory[j] != NULL && i < words; i++) {
                if (memory[j][i] != hash32(base + i, pass)) {
                    if (sResult.holdFirst == noAddress) {
                        sResult.holdFirst = (base + i) * 4;
                    }
                    sResult.holdBad++;
                }
            }
        }
        irqRestore(flags);
    }
    setRank(false);

    for (unsigned j = 0; j < holdMB; j++) {
        unmap(memory[j], mbBytes);
    }
    sResult.holdDone++;
}

void releaseHeld() {
    while (sHeldCount > 0) {
        MmFreeSystemMemory(sHeld[--sHeldCount], pageBytes);
    }
    free(sHeld);
    sHeld = NULL;
}

// Contiguous allocations stop at 64 MB, so reach higher memory by taking all the free pages
void claimHighPages() {
    sClaimed = true;
    sHeld = (void**)malloc(heldMax * sizeof(void*));
    if (sHeld == NULL) {
        return;
    }

    unsigned count = 0;
    while (count < heldMax && utils::getFreePhysicalMemory() > keepFreeBytes) {
        void* page = MmAllocateSystemMemory(pageBytes, PAGE_READWRITE | PAGE_NOCACHE);
        if (page == NULL) {
            break;
        }
        sHeld[count++] = page;
    }

    // Freed only now, or the same pages would be handed out again
    for (unsigned i = 0; i < count; i++) {
        const unsigned phys = (unsigned)MmGetPhysicalAddress(sHeld[i]);
        if (phys >= sContigTop && phys + pageBytes <= sResult.startMB * mbBytes) {
            sHeld[sHeldCount++] = sHeld[i];
        } else {
            MmFreeSystemMemory(sHeld[i], pageBytes);
        }
    }
}

// Tests about 1 MB of whatever is free below the tested rank
void lowerStep() {
    const unsigned blocks = (sResult.startMB * mbBytes) / lowBlockBytes;
    if (sLowTried >= blocks) {
        if (!sClaimed) {
            claimHighPages();
            return;
        }
        for (unsigned n = 0; n < mbBytes / pageBytes && sHeldCount > 0; n++) {
            void* page = sHeld[--sHeldCount];
            testBlock((volatile unsigned*)page, (unsigned)MmGetPhysicalAddress(page), pageBytes, -1, sResult.lowBad,
                sResult.lowFirst);
            MmFreeSystemMemory(page, pageBytes);
            sResult.lowTestedKB += pageBytes / 1024;
        }
        return;
    }

    for (unsigned n = 0; n < lowStepBlocks && sLowTried < blocks; n++) {
        const unsigned phys = ((sLowTried * lowStride) % blocks) * lowBlockBytes;
        sLowTried++;

        // Fails when the block is in use
        void* block = MmAllocateContiguousMemoryEx(
            lowBlockBytes, phys, phys + lowBlockBytes - 1, pageBytes, PAGE_READWRITE | PAGE_NOCACHE);
        if (block == NULL) {
            continue;
        }
        if ((unsigned)MmGetPhysicalAddress(block) == phys) {
            if (phys + lowBlockBytes > sContigTop) {
                sContigTop = phys + lowBlockBytes;
            }
            testBlock((volatile unsigned*)block, phys, lowBlockBytes, -1, sResult.lowBad, sResult.lowFirst);
            sResult.lowTestedKB += lowBlockBytes / 1024;
        }
        MmFreeContiguousMemory(block);
    }
}

void chunkStep() {
    const unsigned chip = sResult.chunksDone / sResult.rangeMB;
    const unsigned k = sResult.chunksDone % sResult.rangeMB;
    const unsigned phys = (sResult.startMB + k) * mbBytes;
    sResult.chip = chip;
    sResult.curPhys = phys;

    if (!sResult.thorough && sResult.chipBad[chip] >= earlyFailWords) {
        const unsigned skipped = sResult.rangeMB - k;
        sResult.chipAborted[chip] = true;
        sResult.chipDone[chip] = true;
        sResult.chunksDone += skipped;
        sResult.stepsDone += skipped - 1; // step() counts the last one
        return;
    }

    setRank(true);
    volatile unsigned* memory = map(phys, mbBytes);
    if (memory != NULL) {
        testBlock(memory, phys, mbBytes, (int)chip, sResult.chipBad, sResult.chipFirst);
        unmap(memory, mbBytes);
    } else {
        sResult.mapFailures++;
    }
    setRank(false);

    sResult.chunksDone++;
    sResult.chipDone[chip] = k + 1 == sResult.rangeMB;
}

void release() {
    releaseHeld();
    unmap(sGuardWindow, guardBytes);
    sGuardWindow = NULL;
    if (sGuardBuffer != NULL) {
        MmFreeContiguousMemory(sGuardBuffer);
        sGuardBuffer = NULL;
    }
}

struct Probe {
    unsigned wrong;   // words the upper rank read back wrong
    unsigned changed; // words of our buffer that changed, so the window mirrors it
    unsigned lane[4];
};

// Writes to the upper rank at the address that would mirror a buffer we own, so a missing rank cannot damage anything.
// Returns with the rank on.
bool probeRank(const ramTest::Info& info, Probe& probe) {
    memset(&probe, 0, sizeof(probe));
    D3DDevice::BlockUntilIdle();
    sOldTop = info.top;
    sOldConfig = info.nvConfig;
    sTestTop = info.endMB == 256 ? top256 : top128;

    const unsigned words = guardBytes / 4;
    sGuardBuffer = (unsigned*)MmAllocateContiguousMemory(guardBytes);
    if (sGuardBuffer == NULL) {
        return false;
    }
    for (unsigned i = 0; i < words; i++) {
        sGuardBuffer[i] = guardFill + i;
    }
    flushCache();

    sGuardWindow = map((unsigned)MmGetPhysicalAddress(sGuardBuffer) + info.startMB * mbBytes, guardBytes);
    if (sGuardWindow == NULL) {
        release();
        return false;
    }

    sActive = true;
    setRank(true);
    for (unsigned i = 0; i < words; i++) {
        sGuardWindow[i] = hash32(i, 0);
    }
    for (unsigned i = 0; i < words; i++) {
        if (sGuardWindow[i] != hash32(i, 0)) {
            probe.wrong++;
            probe.lane[(i >> 2) & 3]++;
        }
    }
    flushCache();
    for (unsigned i = 0; i < words; i++) {
        if (sGuardBuffer[i] != guardFill + i) {
            probe.changed++;
        }
    }
    return true;
}
} // namespace

ramTest::Info ramTest::info() {
    Info info;
    memset(&info, 0, sizeof(info));
    ULONG top = 0;
    HalReadWritePCISpace(0, 0, 0x84, &top, sizeof(top), FALSE);
    info.top = top;
    info.nvConfig = *nvMemCfg;
    if (top != top64 && top != top128 && top != top256) {
        return info;
    }
    info.visibleMB = (top + 1) >> 20;

    if (top == top64) {
        info.rankMB = 64;
        info.testable = true;
    } else if (top == top128 && *nvMemGeometry == geometry256Mbit) {
        info.rankMB = 128;
        info.testable = true;
    } else {
        info.rankMB = top == top128 ? 64 : 128; // both ranks visible
    }
    if (info.testable) {
        info.startMB = info.rankMB;
        info.endMB = info.rankMB * 2;
    }
    return info;
}

ramTest::Installed ramTest::detect() {
    Installed installed;
    memset(&installed, 0, sizeof(installed));
    const Info current = info();
    installed.visibleMB = current.visibleMB;
    installed.rankMB = current.rankMB;
    installed.ranks = current.rankMB != 0 ? current.visibleMB / current.rankMB : 0;
    installed.chips = installed.ranks * 4;
    installed.installedMB = current.visibleMB;
    installed.upper = UpperNone;
    if (!current.testable) {
        return installed;
    }

    installed.upper = UpperUnknown;
    Probe probe;
    if (sActive || !probeRank(current, probe)) {
        return installed;
    }
    end();

    if (probe.changed != 0) {
        installed.upper = UpperAbsent;
        return installed;
    }
    for (int i = 0; i < 4; i++) {
        if (probe.lane[i] == 0) {
            installed.upperChipsOk++;
        }
    }
    if (installed.upperChipsOk == 0) {
        installed.upper = UpperNoResponse;
        return installed;
    }
    installed.upper = installed.upperChipsOk == 4 ? UpperFull : UpperPartial;
    installed.installedMB += current.rankMB;
    installed.ranks++;
    installed.chips += installed.upperChipsOk;
    return installed;
}

bool ramTest::begin(bool thorough) {
    if (sActive) {
        return false;
    }
    memset(&sResult, 0, sizeof(sResult));
    for (int i = 0; i < 4; i++) {
        sResult.chipFirst[i] = noAddress;
        sResult.lowFirst[i] = noAddress;
    }
    sResult.holdFirst = noAddress;
    sLowTried = 0;
    sContigTop = 0;
    sClaimed = false;

    const Info current = info();
    if (!current.testable) {
        return false;
    }
    sResult.thorough = thorough;
    sResult.startMB = current.startMB;
    sResult.endMB = current.endMB;
    sResult.rangeMB = current.endMB - current.startMB;
    sResult.chunksTotal = 4 * sResult.rangeMB; // one chip at a time over the whole range
    sResult.stepsTotal = sResult.chunksTotal;
    sResult.phase = PhaseChunks;
    if (thorough) {
        sResult.phase = PhaseAddress;
        sResult.holdTotal = sResult.rangeMB / holdMB;
        // One step per MB below the rank. Above 64 MB, one to claim the pages and one per MB of them.
        sResult.lowSteps = sResult.startMB + (sResult.startMB > 64 ? sResult.startMB - 64 + 2 : 0);
        sResult.stepsTotal += 1 + sResult.lowSteps + sResult.holdTotal;
    }

    Probe probe;
    if (!probeRank(current, probe)) {
        return false;
    }
    sResult.guardWrong = probe.wrong;
    // A mirror stops the test. Bad words alone mean a bad chip, which the test will name.
    if (probe.changed != 0) {
        sResult.guardFailed = true;
        end();
        return false;
    }
    setRank(false);
    return true;
}

bool ramTest::step() {
    if (!sActive || sResult.stepsDone >= sResult.stepsTotal) {
        return false;
    }

    if (sResult.phase == PhaseAddress) {
        addressTest();
        sResult.phase = PhaseChunks;
    } else if (sResult.phase == PhaseChunks) {
        chunkStep();
        if (sResult.thorough && sResult.chunksDone >= sResult.chunksTotal) {
            sResult.phase = PhaseLower;
        }
    } else if (sResult.phase == PhaseLower) {
        lowerStep();
        sResult.lowStepsDone++;
        if (sClaimed && sHeldCount == 0) { // no high pages left
            sResult.stepsDone += sResult.lowSteps - sResult.lowStepsDone;
            sResult.lowStepsDone = sResult.lowSteps;
        }
        if (sResult.lowStepsDone >= sResult.lowSteps) {
            releaseHeld();
            sResult.phase = PhaseHold;
        }
    } else {
        holdTest();
    }
    sResult.stepsDone++;
    return sResult.stepsDone < sResult.stepsTotal;
}

void ramTest::end() {
    if (sActive) {
        D3DDevice::BlockUntilIdle();
        setRamConfig(sOldTop, sOldConfig);
        sRankOn = false;
        sActive = false;
    }
    release();
}

const ramTest::Result& ramTest::result() {
    return sResult;
}

bool ramTest::passed() {
    const Result& r = sResult;
    for (int i = 0; i < 4; i++) {
        if (r.chipBad[i] != 0 || r.lowBad[i] != 0) {
            return false;
        }
    }
    if (r.thorough && (!r.addrDone || r.addrBadMask != 0 || r.holdDone != r.holdTotal || r.holdBad != 0 ||
                          r.lowTestedKB < 1024)) {
        return false;
    }
    return !r.guardFailed && r.guardWrong == 0 && r.chunksTotal != 0 && r.chunksDone == r.chunksTotal &&
           r.mapFailures == 0;
}

#endif
