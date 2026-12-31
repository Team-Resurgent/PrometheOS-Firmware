#pragma once

#include "modchipSmartxxBase.h"

class modchipSmartxx : public modchipSmartxxBase {
  public:
    modchipSmartxx();

  protected:
    const lcdConfig& getLcdConfig();
};
