#include "displaySPI2PARSmartxx.h"

static displayDriver* mInstance = NULL;

displayDriver* displaySPI2PARSmartxx::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displaySPI2PARSmartxx();
    }
    return mInstance;
}

void displaySPI2PARSmartxx::writeValue(uint8_t value) {
    writeValueCsClk(value, SMARTXX_REGISTER_DISP_O, SMARTXX_SPI_CS_BIT, SMARTXX_SPI_CLK_BIT, SMARTXX_SPI_MOSI_BIT);
}
