#pragma once

#include "displaySPI2PAR.h"

// D7 = CLK
// D6 = MOSI
// D5 = CS

// WriteToIO(XBLAST_IO, (GenPurposeIOs.GPO3 << 7) | (GenPurposeIOs.GPO2 << 6) | (GenPurposeIOs.GPO1 << 5) |
// (GenPurposeIOs.GPO0 << 4) | GenPurposeIOs.EN_5V);

class displaySPI2PARAladdin : displaySPI2PAR {
  public:
    static displayDriver* getInstance();

  protected:
    void begin();
    void writeValue(uint8_t value);
};
