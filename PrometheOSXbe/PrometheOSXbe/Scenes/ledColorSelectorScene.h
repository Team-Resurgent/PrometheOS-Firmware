#pragma once

#include "scene.h"

#include "../xboxinternals.h"

class ledColorSelectorScene : public scene {
  public:
    ledColorSelectorScene();
    void update();
    void render();
    uint8_t getLedColor();

  private:
    int mSelectedControl;
    uint8_t mCancelled;
    uint8_t mLedColor;
};
