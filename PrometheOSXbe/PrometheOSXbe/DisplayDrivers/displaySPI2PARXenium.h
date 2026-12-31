#pragma once

#include "displaySPI2PAR.h"

class displaySPI2PARXenium : displaySPI2PAR {
  public:
    static displayDriver* getInstance();

  protected:
    void writeValue(uint8_t value);
    bool hasLcdInfo();
};
