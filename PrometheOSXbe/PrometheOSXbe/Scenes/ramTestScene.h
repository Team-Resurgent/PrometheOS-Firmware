#pragma once

#include "../ramTest.h"
#include "scene.h"

class ramTestScene : public scene {
  public:
    ramTestScene();
    ~ramTestScene();
    void update();
    void render();

  private:
    enum State { StateDetect, StateReady, StateStarting, StateRunning, StateDone, StateUnavailable };

    bool canTest() const;
    void renderReady(int y);
    void renderRun(int y);

    State mState;
    bool mThorough;
    int mSelectedControl;
    int mDelay; // frames to draw before the screen is blocked
    ramTest::Installed mInstalled;
};
