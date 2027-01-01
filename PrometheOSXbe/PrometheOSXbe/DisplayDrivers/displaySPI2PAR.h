#pragma once

#include "displayDriver.h"

// The "SPI2PAR" serial LCD module speaks one command protocol whatever carries the bytes. A subclass only says how a
// byte reaches the module (writeValue) and, optionally, what to do before the first command (begin).
class displaySPI2PAR : public displayDriver {
  public:
    bool isSpi2Par();
    char* getModel();
    void init();
    void printMessage(const char* message);
    void setCursorPosition(uint8_t row, uint8_t col);
    void getSupport(bool& lcdInfo, bool& backlight, bool& contrast);
    void setBacklight(uint8_t backlight);
    void setContrast(uint8_t contrast);
    uint8_t getI2cAddressCount();
    uint8_t getI2cAddress(uint8_t index);

  protected:
    virtual void writeValue(uint8_t value) = 0;
    virtual void begin() {
    }
    virtual bool hasLcdInfo() {
        return false;
    }

    // MSB-first bit-bang on a data port with CS (active low), CLK and MOSI bits: the Aladdin and SmartXX wiring.
    void writeValueCsClk(uint8_t value, uint16_t port, uint8_t csBit, uint8_t clkBit, uint8_t mosiBit);
};
