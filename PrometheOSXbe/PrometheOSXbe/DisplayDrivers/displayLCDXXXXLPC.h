#pragma once

#include "displayLCDXXXX.h"

class displayLCDXXXXLPC : displayLCDXXXX {
  public:
    static displayDriver* getInstance();

  protected:
    void begin();
    void expanderWrite(uint8_t value);

  private:
    bool mIsConnected;
};
