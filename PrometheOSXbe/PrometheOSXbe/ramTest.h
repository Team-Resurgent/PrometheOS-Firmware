#pragma once

#include <stdint.h>

// Tests the upper RAM rank when the boot code has left it off. It is switched on only while testing, then restored.
// Chips are told apart by address bits 5:4.
class ramTest {
  public:
    enum Phase { PhaseAddress, PhaseChunks, PhaseLower, PhaseHold };

    enum Upper {
        UpperNone,       // every rank is already visible
        UpperAbsent,     // no rank there, the addresses mirror low memory
        UpperNoResponse, // no chip answers
        UpperPartial,    // 1 to 3 of 4 chips answer
        UpperFull,       // all 4 chips answer
        UpperUnknown     // could not probe
    };

    struct Info {
        uint32_t top;      // northbridge top of RAM
        uint32_t nvConfig; // NV2A memory config
        uint32_t visibleMB;
        uint32_t rankMB; // 64 or 128, 0 if unknown
        bool testable;   // there is a rank left to switch on
        uint32_t startMB, endMB;
    };

    struct Installed {
        uint32_t visibleMB;
        uint32_t rankMB;
        uint32_t installedMB; // visible plus the upper rank when it answers
        uint32_t chips;
        uint32_t ranks;
        Upper upper;
        uint32_t upperChipsOk;
    };

    struct Result {
        uint32_t startMB, endMB;
        uint32_t rangeMB;
        uint32_t chip;    // chip being tested, 0 to 3
        uint32_t curPhys; // block being tested
        bool chipDone[4];
        bool chipAborted[4]; // quick test: too many errors, rest skipped
        uint32_t chipBad[4]; // failed word reads
        uint32_t chipFirst[4];
        uint32_t chunksDone, chunksTotal;
        uint32_t mapFailures;
        bool guardFailed;
        uint32_t guardWrong; // words read back wrong by the first probe
        bool thorough;
        Phase phase;
        uint32_t stepsDone, stepsTotal;
        bool addrDone;
        uint32_t addrBadMask; // bit k: probe at start + 2^k failed, bit 31: probe at start
        uint32_t holdDone, holdTotal;
        uint32_t holdBad, holdFirst;
        uint32_t lowBad[4]; // free memory below the tested rank
        uint32_t lowFirst[4];
        uint32_t lowTestedKB;
        uint32_t lowSteps, lowStepsDone;
    };

    static Info info();

    // Probes for the upper rank. Takes a few ms, no frame may be drawn meanwhile.
    static Installed detect();

    // begin(), then step() until it returns false, then end(). Frames can be drawn between steps.
    static bool begin(bool thorough);
    static bool step();
    static void end(); // safe to call at any time
    static const Result& result();
    static bool passed();
};
