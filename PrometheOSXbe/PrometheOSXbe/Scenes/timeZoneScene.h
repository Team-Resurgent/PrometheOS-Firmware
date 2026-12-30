#pragma once

#include "scene.h"
#include "../xboxinternals.h"
#include "../tzParser.h"

// Picks an IANA zone (downloaded over HTTP) and writes it to the EEPROM
class timeZoneScene : public scene {
  public:
    timeZoneScene();
    ~timeZoneScene();
    void update();
    void render();

  private:
    enum State { StateLoading, StateFailed, StateArea, StateZone, StateConfirm, StateSaved, StateDetecting, StateDetectFailed };
    struct Entry {
        uint32_t off;
        char name[44]; // the part after "Area/"
    };
    static DWORD WINAPI downloadThread(LPVOID param);
    static DWORD WINAPI detectThread(LPVOID param);
    void startDetect();
    void buildZoneList(int area);
    void pick(const char* fullName);
    void save();
    int listCount() const;

    State mState;
    char* mBuffer;      // HTTP reply
    uint32_t mBufferCap;
    uint32_t mBody, mBodyLen;
    uint32_t* mOffsets; // zone and link lines
    int mOffsetCount;
    Entry* mZones;      // zones of the area, sorted
    int mZoneCount;
    int mArea, mSel, mTop;
    HANDLE mThread;
    volatile int mDownload; // 0 running, 1 done, 2 failed
    volatile bool mCancel;
    tz::Zone mPick;
    char mPickName[64];
    char mCurrent[96]; // current EEPROM setting
    bool mSaveOk;
    HANDLE mDetectThread;
    volatile int mDetect; // 0 running, 1 got an answer, 2 failed
    volatile bool mDetectCancel;
    char mDetectBuf[512];
    bool mFromDetect;
};
