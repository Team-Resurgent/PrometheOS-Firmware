#include "displaySPI2PARAladdin.h"

static displayDriver* mInstance = NULL;

displayDriver* displaySPI2PARAladdin::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displaySPI2PARAladdin();
    }
    return mInstance;
}

void displaySPI2PARAladdin::begin() {
    utils::ioOutputByte(ALADDIN_REGISTER_IO, ALADDIN_DISP_EN5V);

}

void displaySPI2PARAladdin::writeValue(uint8_t value) {
    writeValueCsClk(value, ALADDIN_REGISTER_DISP_O, ALADDIN_SPI_CS_BIT, ALADDIN_SPI_CLK_BIT, ALADDIN_SPI_MOSI_BIT);
}
