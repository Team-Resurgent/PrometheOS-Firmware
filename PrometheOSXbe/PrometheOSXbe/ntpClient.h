#pragma once
#include "xboxinternals.h"

// Sets the clock (and X-RTC) over NTP once per boot, when enabled
class ntpClient {
  public:
    enum Status { StatusOff, StatusWaitingForNetwork, StatusSyncing, StatusSynced, StatusFailed };
    static void start(); // starts the background thread
    static Status getStatus();
    static const char* getStatusText();
    // Time of the last sync (Unix, UTC) and the correction in ms
    static bool getLastSync(uint64_t* unixSec, int32_t* correctionMs);
};
