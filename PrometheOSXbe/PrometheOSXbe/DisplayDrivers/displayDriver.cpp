#include "displayDriver.h"

void displayDriver::setAddress(uint8_t address) {
    mAddress = address;
}

uint8_t displayDriver::getAddressValue() {
    return mAddress;
}

void displayDriver::setBankValue(uint8_t bank) {
    mBank = bank;
}

uint8_t displayDriver::getBankValue() {
    return mBank;
}

void displayDriver::setSpiValue(uint8_t spi) {
    mSpi = spi;
}

uint8_t displayDriver::getSpiValue() {
    return mSpi;
}

uint8_t displayDriver::backpackAddressCount() {
    return 16;
}

uint8_t displayDriver::backpackAddress(uint8_t index) {
    static const uint8_t addresses[] = {
        0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F};
    return addresses[index];
}
