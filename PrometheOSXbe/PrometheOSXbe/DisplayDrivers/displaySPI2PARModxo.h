#pragma once

#include "displaySPI2PAR.h"

class displaySPI2PARModxo : displaySPI2PAR {
  public:
    static displayDriver* getInstance();

  protected:
    void begin();
    void writeValue(uint8_t value);
};
