#pragma once

#include "scene.h"

#include "../pointerVector.h"
#include "../fileSystem.h"

enum filePickerType {
    filePickerTypeBios = 0,
    filePickerTypeEeprom = 1,
    filePickerTypeUpdate = 2,
    filePickerTypeUpdateRecovery = 3,
    filePickerTypeXbe = 4
};

class filePickerScene : public scene {
  public:
    filePickerScene(filePickerType filePickerType, bool useDevPath = false, bool hideMMU = false, const char* initialPath = NULL);
    ~filePickerScene();
    void update();
    void render();
    char* getFilePath();
    // Shared closing callback: takes the picked path and goes to scene 1
    static void handleClosing(sceneResult result, scene* picker, char** filePath, uint32_t* currentSceneId, uint32_t cancelSceneId);

  private:
    pointerVector<fileSystem::FileInfoDetail*>* getFileInfoDetails();
    bool canLaunchHighlightedFile();

  private:
    bool mInitialized;
    bool mUseDevPath;
    bool mHideMMU;
    char* mInitialPath;
    filePickerType mFilePickerType;
    int mSelectedControl;
    int mScrollPosition;
    pointerVector<char*>* mMountedDrives;
    char* mCurrentPath;
    pointerVector<fileSystem::FileInfoDetail*>* mFileInfoDetails;
    char* mFilePath;
};
