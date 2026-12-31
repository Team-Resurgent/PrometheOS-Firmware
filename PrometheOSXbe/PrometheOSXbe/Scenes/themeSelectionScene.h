#pragma once

#include "scene.h"
#include "sceneManager.h"

#include "../pointerMap.h"

// Pick a skin or a sound pack: "Random", the built-in default/none, then every folder found.
class themeSelectionScene : public scene {
  public:
    enum Kind { KindSkin, KindSoundPack };

    themeSelectionScene(Kind kind);
    ~themeSelectionScene();
    void update();
    void render();

  private:
    void apply(const char* name);

    Kind mKind;
    int mSelectedControl;
    pointerVector<char*>* mMenuItems;
};
