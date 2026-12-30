#pragma once

#include "modchip.h"
#include "xboxinternals.h"

// Bounded waits on a flash chip
namespace flashWait {

const DWORD programMs = 100;
const DWORD eraseMs = 8000;
const DWORD portMs = 3000;

// Byte program done: the cell reads back as value
inline bool programmed(volatile uint8_t* cell, uint8_t value) {
    if (*cell == value) {
        return true;
    }
    const DWORD start = GetTickCount();
    while (*cell != value) {
        if (GetTickCount() - start > programMs) {
            return false;
        }
    }
    return true;
}

// Erase done: the toggle bit stops
inline bool erased(volatile uint8_t* cell) {
    const DWORD start = GetTickCount();
    for (;;) {
        const uint8_t first = *cell;
        const uint8_t second = *cell;
        if (first == second) {
            return true;
        }
        if (GetTickCount() - start > eraseMs) {
            return false;
        }
    }
}

// Intel status register ready
inline bool ready(volatile uint8_t* cell, DWORD timeout) {
    const DWORD start = GetTickCount();
    while ((*cell & 0x80) == 0) {
        if (GetTickCount() - start > timeout) {
            return false;
        }
    }
    return true;
}

// ModXo: wait until the port reads zero, or non-zero
inline bool port(uint16_t address, bool zero, DWORD interval) {
    const DWORD start = GetTickCount();
    do {
        Sleep(interval);
        if ((modchip::inputByte(address) == 0) == zero) {
            return true;
        }
    } while (GetTickCount() - start <= portMs);
    return false;
}

} // namespace flashWait
