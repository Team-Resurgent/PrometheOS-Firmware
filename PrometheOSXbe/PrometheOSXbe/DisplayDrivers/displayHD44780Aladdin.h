#pragma once

#include "displayHD44780Io.h"

class displayHD44780Aladdin : displayHD44780Io {
  public:
    static displayDriver* getInstance();
    void getSupport(bool& lcdInfo, bool& backlight, bool& contrast);
    void setBacklight(uint8_t backlight);
    void setContrast(uint8_t contrast);

  protected:
    void initTail();
};
