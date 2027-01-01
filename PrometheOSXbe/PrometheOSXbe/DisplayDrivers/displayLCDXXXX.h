#pragma once

#include "displayDriver.h"

// An HD44780 behind a PCF8574 I2C backpack, driven 4 bits at a time. A subclass says how a byte reaches the backpack
// (expanderWrite) and what to do before the first transfer (begin).
class displayLCDXXXX : public displayDriver {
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
    virtual void begin() = 0;
    virtual void expanderWrite(uint8_t value) = 0;

  private:
    void pulseEnable(uint8_t value);
    void write4bits(uint8_t value);
    void send(uint8_t value, uint8_t mode);
    void command(uint8_t value);
    void writeChar(uint8_t value);
};
