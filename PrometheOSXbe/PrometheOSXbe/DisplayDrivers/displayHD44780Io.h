#pragma once

#include "displayDriver.h"

// An HD44780 wired straight to the modchip's I/O ports in 4-bit mode (Aladdin and SmartXX use the same pins and port
// numbers). A subclass supplies the backlight/contrast handling, which is where the two chips differ.
class displayHD44780Io : public displayDriver {
  public:
    bool isSpi2Par();
    char* getModel();
    void init();
    void printMessage(const char* message);
    void setCursorPosition(uint8_t row, uint8_t col);
    uint8_t getI2cAddressCount();
    uint8_t getI2cAddress(uint8_t index);

  protected:
    // After the controller is set up: write the backlight/contrast registers (and wait).
    virtual void initTail() = 0;

  private:
    void writeValue(uint8_t value, uint8_t command);
};
