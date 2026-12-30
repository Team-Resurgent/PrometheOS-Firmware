#include "ntpClient.h"
#include "ntpProtocol.h"
#include "context.h"
#include "network.h"
#include "netFetch.h"
#include "rtcManager.h"
#include "settingsManager.h"
#include "utils.h"
#include <stdio.h>
#include "xboxConfig.h"

namespace {
const char* const ntpHosts[] = {"pool.ntp.org", "time.cloudflare.com", "time.windows.com"};
const DWORD replyTimeoutMs = 3000;
const DWORD retryDelayMs = 30000;
const int maxTries = 5;

volatile int sStatus = ntpClient::StatusOff;
const char* volatile sDetail = "";
HANDLE sThread = NULL;
volatile bool sHaveSync = false;
volatile uint64_t sSyncUnix = 0;
volatile int32_t sSyncCorrectionMs = 0;

// unixMs includes half the round trip
bool query(uint32_t addr, uint64_t& unixMs) {
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET)
        return false;

    uint32_t tick = GetTickCount();
    uint32_t cookieHi = tick ^ 0x4E545021u, cookieLo = tick * 2654435761u + 0x9E3779B9u;
    uint8_t req[ntpProto::packetSize];
    ntpProto::buildRequest(req, cookieHi, cookieLo);

    sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(123);
    to.sin_addr.s_addr = addr;

    bool ok = false;
    DWORD t0 = GetTickCount();
    if (sendto(s, (const char*)req, sizeof(req), 0, (sockaddr*)&to, sizeof(to)) == (int)sizeof(req)) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(s, &readable);
        timeval tv;
        tv.tv_sec = replyTimeoutMs / 1000;
        tv.tv_usec = (replyTimeoutMs % 1000) * 1000;
        if (select(0, &readable, NULL, NULL, &tv) > 0) {
            uint8_t reply[128];
            int n = recvfrom(s, (char*)reply, sizeof(reply), 0, NULL, NULL);
            DWORD t1 = GetTickCount();
            if (n > 0 && ntpProto::parseReply(reply, (uint32_t)n, cookieHi, cookieLo, &unixMs) == ntpProto::ParseOk) {
                unixMs += (t1 - t0) / 2;
                ok = ntpProto::plausible(unixMs);
            }
        }
    }
    closesocket(s);
    return ok;
}

void applyTime(uint64_t unixMs) {
    uint64_t t = unixMs * 10000ULL + 116444736000000000ULL; // 100ns since 1601
    LARGE_INTEGER utc;
    utc.QuadPart = (LONGLONG)t;
    LARGE_INTEGER before;
    KeQuerySystemTime(&before);
    NtSetSystemTime(&utc, NULL);
    LONGLONG diff = (utc.QuadPart - before.QuadPart) / 10000; // ms
    sSyncCorrectionMs = diff > 2000000000LL ? 2000000000 : (diff < -2000000000LL ? -2000000000 : (int32_t)diff);
    sSyncUnix = unixMs / 1000;
    sHaveSync = true;
    if (xboxConfig::getHasXRtc()) {
        rtcManager::writeSystemTimeUtc(); // X-RTC holds UTC
    }
}

bool syncOnce() {
    for (size_t h = 0; h < sizeof(ntpHosts) / sizeof(ntpHosts[0]); h++) {
        uint32_t addr = 0;
        if (!netFetch::resolve(ntpHosts[h], addr)) {
            sDetail = "NTP failed: DNS lookup";
            continue;
        }
        uint64_t unixMs = 0;
        if (query(addr, unixMs)) {
            applyTime(unixMs);
            return true;
        }
        sDetail = "NTP failed: no valid reply";
    }
    return false;
}

DWORD WINAPI worker(LPVOID) {
    bool synced = false;
    int tries = 0;
    DWORD nextTry = 0;
    for (;;) {
        Sleep(2000);
        if (!settingsManager::getNtpEnable()) {
            sStatus = ntpClient::StatusOff;
            synced = false;
            tries = 0;
            nextTry = 0;
            continue;
        }
        if (synced)
            continue;
        if (!netFetch::networkUsable()) {
            sStatus = ntpClient::StatusWaitingForNetwork;
            sDetail = netFetch::whyNot();
            continue;
        }
        if (tries >= maxTries)
            continue; // gave up until the setting is toggled
        if (nextTry != 0 && (LONG)(GetTickCount() - nextTry) < 0)
            continue;
        sStatus = ntpClient::StatusSyncing;
        sDetail = "";
        if (syncOnce()) {
            synced = true;
            sStatus = ntpClient::StatusSynced;
        } else {
            tries++;
            nextTry = GetTickCount() + retryDelayMs;
            sStatus = ntpClient::StatusFailed;
        }
    }
    return 0;
}
} // namespace

void ntpClient::start() {
    if (sThread == NULL)
        sThread = CreateThread(0, 0, worker, 0, 0, NULL);
}

ntpClient::Status ntpClient::getStatus() {
    return (Status)sStatus;
}

bool ntpClient::getLastSync(uint64_t* unixSec, int32_t* correctionMs) {
    if (!sHaveSync)
        return false;
    *unixSec = sSyncUnix;
    *correctionMs = sSyncCorrectionMs;
    return true;
}

const char* ntpClient::getStatusText() {
    switch (sStatus) {
    case StatusWaitingForNetwork:
    {
        static char text[64];
        snprintf(text, sizeof(text), "NTP: waiting - %s", sDetail[0] ? sDetail : "network");
        return text;
    }
    case StatusSyncing:
        return "NTP: syncing...";
    case StatusSynced:
        return "NTP: time set";
    case StatusFailed:
        return sDetail[0] ? sDetail : "NTP failed";
    default:
        return "";
    }
}
