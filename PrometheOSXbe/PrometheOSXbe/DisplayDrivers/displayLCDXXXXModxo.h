#pragma once

#include "displayLCDXXXX.h"

class displayLCDXXXXModxo : displayLCDXXXX {
  public:
    static displayDriver* getInstance();

  protected:
    void begin();
    void expanderWrite(uint8_t value);
};
