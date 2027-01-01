#include "displaySPI2PARXenium.h"

static displayDriver* mInstance = NULL;

displayDriver* displaySPI2PARXenium::getInstance() {
    if (mInstance == NULL) {
        mInstance = new displaySPI2PARXenium();
    }
    return mInstance;
}

bool displaySPI2PARXenium::hasLcdInfo() {
    return true;
}

void displaySPI2PARXenium::writeValue(uint8_t value) {
    uint8_t spi = getSpiValue();
    uint8_t bank = getBankValue();

    // SPI mode 3, MSB first, CS (active low) framing each byte, as XeniumOS does. CPLDs without a CS
    // output (most OpenXenium CPLDs) ignore bit 5, so this is the same as before there.
    spi |= XENIUM_SPI_CLK_BIT;
    utils::ioOutputByte(XENIUM_REGISTER_BANKING, (spi | bank));
    spi &= ~XENIUM_SPI_CS_BIT;
    utils::ioOutputByte(XENIUM_REGISTER_BANKING, (spi | bank));
    utils::uSleep(0x1c);

    uint8_t i = 8;
    do {
        utils::uSleep(0x1c);

        if ((value & 0x80) > 0) {
            spi |= XENIUM_SPI_MOSI_BIT;
        } else {
            spi &= ~XENIUM_SPI_MOSI_BIT;
        }
        utils::ioOutputByte(XENIUM_REGISTER_BANKING, (spi | bank));

        spi &= ~XENIUM_SPI_CLK_BIT;
        utils::ioOutputByte(XENIUM_REGISTER_BANKING, (spi | bank));
        utils::uSleep(0x1c);

        spi |= XENIUM_SPI_CLK_BIT;
        utils::ioOutputByte(XENIUM_REGISTER_BANKING, (spi | bank));

        value = value << 1;
        i--;
    } while (i > 0);

    spi |= XENIUM_SPI_CS_BIT;
    utils::ioOutputByte(XENIUM_REGISTER_BANKING, (spi | bank));

    setSpiValue(spi);
}
