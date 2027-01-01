#pragma once

#include "modchipSmartxxBase.h"

class modchipSmartxxOpx : public modchipSmartxxBase {
  public:
    modchipSmartxxOpx();

  protected:
    const lcdConfig& getLcdConfig();
};
