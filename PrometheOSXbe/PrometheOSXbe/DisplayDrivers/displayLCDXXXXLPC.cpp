#include "displayLCDXXXXLPC.h"

static displayDriver* mInstance = NULL;

displayDriver* displayLCDXXXXLPC::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displayLCDXXXXLPC();
    }
    return mInstance;
}

void displayLCDXXXXLPC::begin() {
    mIsConnected = true;
}

// Over the Xbox SMBus; stops talking to the backpack after the first failed write.
void displayLCDXXXXLPC::expanderWrite(uint8_t value) {
    uint8_t address = getI2cAddress(getAddressValue());
    uint8_t bl = 0x08;

    if (mIsConnected) {
        NTSTATUS status = HalWriteSMBusValue(address << 1, 0, 0xff, (value | bl));
        if (status != STATUS_SUCCESS) {
            mIsConnected = false;
        }
    }
}
