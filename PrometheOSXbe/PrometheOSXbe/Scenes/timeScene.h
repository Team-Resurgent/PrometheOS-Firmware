#pragma once

#include "scene.h"
#include "../xboxinternals.h"

// Date/time, X-RTC, time zone and NTP settings
class timeScene : public scene {
  public:
    timeScene();
    void update();
    void render();

  private:
    int itemCount() const;
    int mSelectedControl;
    DWORD mRtcReadAt;
    int64_t mRtcLocalSecs; // cached, read once a second
    bool mRtcValid;
};
