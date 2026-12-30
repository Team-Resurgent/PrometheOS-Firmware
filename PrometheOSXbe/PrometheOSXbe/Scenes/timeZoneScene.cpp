#include "timeZoneScene.h"
#include "sceneManager.h"

#include "../context.h"
#include "../drawing.h"
#include "../component.h"
#include "../inputManager.h"
#include "../netFetch.h"
#include "../rtcManager.h"
#include "../theme.h"
#include "../xboxConfig.h"
#include "../XKUtils/XKEEPROM.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {
const char* const areas[] = {"Africa", "America", "Antarctica", "Arctic", "Asia", "Atlantic", "Australia", "Europe", "Indian", "Pacific", "UTC"};
const int areaCount = sizeof(areas) / sizeof(areas[0]);
const char* const monthNames[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char* const dayNames[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* const weekNames[] = {"", "1st", "2nd", "3rd", "4th", "last"};
const int maxItems = 6;
const uint32_t bufferCap = 160 * 1024;

void offsetText(int32_t biasMin, char* out, size_t n) {
    int32_t off = -biasMin;
    int32_t a = off < 0 ? -off : off;
    snprintf(out, n, "UTC%c%02d:%02d", off < 0 ? '-' : '+', (int)(a / 60), (int)(a % 60));
}

void ruleText(const uint8_t* d, char* out, size_t n) {
    snprintf(out, n, "%s %s in %s at %02d:00", weekNames[d[1] > 5 ? 5 : d[1]], dayNames[d[2] % 7], monthNames[d[0] > 12 ? 0 : d[0]], (int)d[3]);
}

// EEPROM names are 4 characters, not terminated
void copyName(char* dst, const char* src) {
    for (int i = 0; i < 4 && src[i]; i++)
        dst[i] = src[i];
}

int64_t unixNow() {
    FILETIME ft;
    KeQuerySystemTime((PLARGE_INTEGER)&ft);
    return (int64_t)((((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / 10000000ULL) - 11644473600LL;
}

// local time by the current EEPROM zone
void formatKernelLocal(char* out, size_t n) {
    rtcDateTime l = rtcManager::getXboxDateTime();
    snprintf(out, n, "20%02d-%02d-%02d %02d:%02d:%02d", l.year, l.month, l.day, l.hour, l.min, l.sec);
}

void line(int y, uint32_t col, const char* fmt, ...) {
    char b[160];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof(b), fmt, a);
    va_end(a);
    drawing::drawBitmapString(context::getBitmapFontSmall(), b, col, 40, y);
}
} // namespace

timeZoneScene::timeZoneScene() {
    mBuffer = NULL;
    mBufferCap = bufferCap;
    mBody = mBodyLen = 0;
    mOffsets = NULL;
    mOffsetCount = 0;
    mZones = NULL;
    mZoneCount = 0;
    mArea = mSel = mTop = 0;
    mThread = NULL;
    mDownload = 0;
    mCancel = false;
    memset(&mPick, 0, sizeof(mPick));
    mPickName[0] = 0;
    mSaveOk = false;
    mDetectThread = NULL;
    mDetect = 0;
    mDetectCancel = false;
    mDetectBuf[0] = 0;
    mFromDetect = false;

    XKEEPROM::TimeZoneData cur;
    XKEEPROM* eeprom = new XKEEPROM();
    eeprom->ReadFromXBOX();
    eeprom->GetTimeZone(cur);
    delete (eeprom);
    char off[24], sn[5], dn[5];
    offsetText(cur.bias, off, sizeof(off));
    memcpy(sn, cur.stdName, 4);
    sn[4] = 0;
    memcpy(dn, cur.dltName, 4);
    dn[4] = 0;
    if (cur.dltDate[0])
        snprintf(mCurrent, sizeof(mCurrent), "Current: %s  %s / %s", off, sn, dn);
    else
        snprintf(mCurrent, sizeof(mCurrent), "Current: %s  %s (no daylight saving)", off, sn);

    mBuffer = (char*)malloc(mBufferCap);
    mOffsets = (uint32_t*)malloc(1500 * sizeof(uint32_t));
    mZones = (Entry*)malloc(400 * sizeof(Entry));
    if (!mBuffer || !mOffsets || !mZones) {
        mDownload = 2;
        mState = StateFailed;
        return;
    }
    if (!netFetch::networkUsable()) {
        mDownload = 2;
        mState = StateFailed;
        return;
    }
    mState = StateLoading;
    mThread = CreateThread(0, 0, downloadThread, this, 0, NULL);
    if (!mThread) {
        mDownload = 2;
        mState = StateFailed;
    }
}

timeZoneScene::~timeZoneScene() {
    mCancel = true;
    mDetectCancel = true;
    if (mDetectThread) {
        WaitForSingleObject(mDetectThread, 5000);
        CloseHandle(mDetectThread);
    }
    if (mThread) {
        WaitForSingleObject(mThread, 5000); // httpGet polls mCancel
        CloseHandle(mThread);
    }
    free(mBuffer);
    free(mOffsets);
    free(mZones);
}

DWORD WINAPI timeZoneScene::downloadThread(LPVOID param) {
    timeZoneScene* s = (timeZoneScene*)param;
    bool ok = netFetch::httpGet("data.iana.org", "/time-zones/data/tzdata.zi", s->mBuffer, s->mBufferCap, &s->mBody, &s->mBodyLen, &s->mCancel);
    s->mDownload = ok ? 1 : 2;
    return 0;
}

// ip-api.com sees the public IP, so this runs only when picked
DWORD WINAPI timeZoneScene::detectThread(LPVOID param) {
    timeZoneScene* s = (timeZoneScene*)param;
    uint32_t body = 0, bodyLen = 0;
    bool ok = netFetch::httpGet("ip-api.com", "/line/?fields=timezone", s->mDetectBuf, sizeof(s->mDetectBuf), &body, &bodyLen, &s->mDetectCancel);
    if (ok) {
        // accept zone name characters only
        uint32_t n = 0;
        char name[64];
        for (uint32_t i = 0; i < bodyLen && n < sizeof(name) - 1; i++) {
            const char c = s->mDetectBuf[body + i];
            if (c == '\r' || c == '\n')
                break;
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '/' || c == '_' || c == '-' || c == '+')
                name[n++] = c;
            else {
                n = 0;
                break;
            }
        }
        name[n] = 0;
        ok = n >= 3;
        if (ok)
            memcpy(s->mDetectBuf, name, n + 1);
    }
    s->mDetect = ok ? 1 : 2;
    return 0;
}

void timeZoneScene::startDetect() {
    if (mDetectThread) {
        WaitForSingleObject(mDetectThread, 1000);
        CloseHandle(mDetectThread);
        mDetectThread = NULL;
    }
    mDetect = 0;
    mDetectCancel = false;
    if (!netFetch::networkUsable()) {
        mState = StateDetectFailed;
        return;
    }
    mState = StateDetecting;
    mDetectThread = CreateThread(0, 0, detectThread, this, 0, NULL);
    if (!mDetectThread)
        mState = StateDetectFailed;
}

int timeZoneScene::listCount() const {
    return mState == StateArea ? areaCount + 1 : mZoneCount;
}

void timeZoneScene::buildZoneList(int area) {
    mZoneCount = 0;
    const char* d = mBuffer + mBody;
    size_t prefixLen = strlen(areas[area]);
    for (int i = 0; i < mOffsetCount && mZoneCount < 400; i++) {
        char name[64];
        tz::zoneName(d, mBodyLen, mOffsets[i], name, sizeof(name));
        if (strncmp(name, areas[area], prefixLen) != 0 || name[prefixLen] != '/')
            continue;
        Entry& e = mZones[mZoneCount];
        e.off = mOffsets[i];
        strncpy(e.name, name + prefixLen + 1, sizeof(e.name) - 1);
        e.name[sizeof(e.name) - 1] = 0;
        for (int k = 0; e.name[k]; k++)
            if (e.name[k] == '_')
                e.name[k] = ' ';
        // insertion sort
        int j = mZoneCount++;
        while (j > 0 && strcmp(mZones[j - 1].name, mZones[j].name) > 0) {
            Entry t = mZones[j - 1];
            mZones[j - 1] = mZones[j];
            mZones[j] = t;
            j--;
        }
    }
}

void timeZoneScene::pick(const char* fullName) {
    strncpy(mPickName, fullName, sizeof(mPickName) - 1);
    mPickName[sizeof(mPickName) - 1] = 0;
    mPick = tz::resolve(mBuffer + mBody, mBodyLen, mPickName);
    mState = StateConfirm;
}

void timeZoneScene::save() {
    XKEEPROM::TimeZoneData t;
    memset(&t, 0, sizeof(t));
    t.bias = mPick.biasMin;
    copyName(t.stdName, mPick.stdName);
    if (mPick.hasDst && mPick.dstFits) {
        copyName(t.dltName, mPick.dltName);
        memcpy(t.stdDate, mPick.stdDate, 4);
        memcpy(t.dltDate, mPick.dltDate, 4);
        t.stdBias = mPick.stdBiasMin;
        t.dltBias = mPick.dltBiasMin;
    }
    XKEEPROM* eeprom = new XKEEPROM();
    eeprom->ReadFromXBOX();
    eeprom->SetTimeZone(t);
    eeprom->WriteToXBOX();
    delete (eeprom);
    mSaveOk = true;
    mState = StateSaved;
}

void timeZoneScene::update() {
    if (mState == StateLoading) {
        if (mDownload == 1) {
            mOffsetCount = tz::listZones(mBuffer + mBody, mBodyLen, mOffsets, 1500);
            mState = mOffsetCount > 0 ? StateArea : StateFailed;
        } else if (mDownload == 2) {
            mState = StateFailed;
        }
    }

    if (mState == StateDetecting && mDetect != 0) {
        if (mDetect == 1) {
            pick(mDetectBuf);
            mFromDetect = true;
            if (!mPick.ok)
                mState = StateDetectFailed; // unknown name
        } else {
            mState = StateDetectFailed;
        }
    }

    if (inputManager::buttonPressed(JoystickButtonB)) {
        if (mState == StateDetecting || mState == StateDetectFailed) {
            mDetectCancel = true;
            mState = StateArea;
        } else if (mState == StateZone) {
            mState = StateArea;
            mSel = mArea + 1; // entry 0 is detect
            mTop = 0;
        } else if (mState == StateConfirm) {
            if (mArea == areaCount - 1 || mFromDetect) {
                mState = StateArea;
            } else {
                mState = StateZone;
            }
        } else {
            sceneManager::popScene();
        }
        return;
    }

    if (mState == StateFailed && inputManager::buttonPressed(JoystickButtonA)) {
        // retry
        if (mThread) {
            WaitForSingleObject(mThread, 1000);
            CloseHandle(mThread);
            mThread = NULL;
        }
        if (mBuffer && mOffsets && mZones && netFetch::networkUsable()) {
            mDownload = 0;
            mState = StateLoading;
            mThread = CreateThread(0, 0, downloadThread, this, 0, NULL);
            if (!mThread) {
                mState = StateFailed;
                mDownload = 2;
            }
        }
        return;
    }

    if (mState == StateDetectFailed && inputManager::buttonPressed(JoystickButtonA)) {
        startDetect();
        return;
    }

    if (mState == StateArea || mState == StateZone) {
        const int count = listCount();
        if (inputManager::buttonPressed(JoystickButtonDpadDown))
            mSel = mSel < count - 1 ? mSel + 1 : 0;
        if (inputManager::buttonPressed(JoystickButtonDpadUp))
            mSel = mSel > 0 ? mSel - 1 : count - 1;
        if (inputManager::buttonPressed(JoystickButtonRightTrigger))
            mSel = mSel + maxItems < count ? mSel + maxItems : count - 1;
        if (inputManager::buttonPressed(JoystickButtonLeftTrigger))
            mSel = mSel - maxItems > 0 ? mSel - maxItems : 0;
        if (mSel < mTop)
            mTop = mSel;
        if (mSel >= mTop + maxItems)
            mTop = mSel - maxItems + 1;

        if (inputManager::buttonPressed(JoystickButtonA)) {
            if (mState == StateArea && mSel == 0) {
                startDetect();
            } else if (mState == StateArea) {
                mArea = mSel - 1;
                mFromDetect = false;
                if (mArea == areaCount - 1) {
                    pick("UTC");
                } else {
                    buildZoneList(mArea);
                    mState = StateZone;
                    mSel = mTop = 0;
                }
            } else if (mZoneCount > 0) {
                char full[64];
                snprintf(full, sizeof(full), "%s/%s", areas[mArea], mZones[mSel].name);
                for (char* c = full; *c; c++)
                    if (*c == ' ')
                        *c = '_';
                pick(full);
            }
        }
    } else if (mState == StateConfirm && inputManager::buttonPressed(JoystickButtonA) && mPick.ok) {
        save();
    }
}

void timeZoneScene::render() {
    component::panel(theme::getPanelFillColor(), theme::getPanelStrokeColor(), 16, 16, 688, 448);
    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(), "Time Zone", theme::getHeaderTextColor(), theme::getHeaderAlign(), 40,
        theme::getHeaderY(), 640);
    const uint32_t text = theme::getTextColor();
    const uint32_t warn = 0xffffc83c;

    if (mState == StateLoading) {
        line(150, text, "Downloading the zone list (IANA tz database)...");
        line(172, theme::getTextDisabledColor(), "B cancels");
    } else if (mState == StateFailed) {
        line(150, 0xffff5a5a, netFetch::networkUsable() ? "Could not download the zone list." : "No network connection.");
        line(172, text, "Check the cable / network settings. \xC2\xA1 Retry");
    } else if (mState == StateDetecting) {
        line(150, text, "Asking ip-api.com which time zone this connection is in...");
        line(172, theme::getTextDisabledColor(), "B cancels");
    } else if (mState == StateDetectFailed) {
        line(150, 0xffff5a5a, netFetch::networkUsable() ? "Could not detect the time zone." : "No network connection.");
        line(172, text, "Pick it from the list instead, or \xC2\xA1 Retry");
    } else if (mState == StateArea || mState == StateZone) {
        line(76, theme::getTextDisabledColor(), "%s", mCurrent);
        line(94, text, mState == StateArea ? "Choose a region" : "%s", areas[mArea]);
        int count = listCount();
        int shown = count - mTop < maxItems ? count - mTop : maxItems;
        int y = 118;
        for (int i = 0; i < shown; i++) {
            int idx = mTop + i;
            const char* label = mState == StateArea ? (idx == 0 ? "Detect from my IP (asks ip-api.com)" : (idx == areaCount ? "UTC (no offset)" : areas[idx - 1])) : mZones[idx].name;
            component::button(mSel == idx, false, label, 160, y, 400, 30);
            y += 40;
        }
        if (count > maxItems)
            line(y - 4, theme::getTextDisabledColor(), "%d / %d   (\xC2\xB2\xC2\xB3 page)", mSel + 1, count);
    } else if (mState == StateConfirm || mState == StateSaved) {
        char a[32], b[32], r1[64], r2[64];
        int y = 80;
        line(y, text, "%s", mPickName);
        y += 28;
        offsetText(mPick.biasMin, a, sizeof(a));
        line(y, text, "Standard time:  %s  %s", a, mPick.stdName);
        y += 20;
        if (mPick.hasDst && mPick.dstFits) {
            offsetText(mPick.biasMin + mPick.dltBiasMin, b, sizeof(b));
            line(y, text, "Daylight time:  %s  %s", b, mPick.dltName);
            y += 20;
            ruleText(mPick.dltDate, r1, sizeof(r1));
            ruleText(mPick.stdDate, r2, sizeof(r2));
            line(y, text, "Starts: %s", r1);
            y += 20;
            line(y, text, "Ends:   %s", r2);
            y += 20;
        } else if (mPick.hasDst) {
            line(y, warn, "This zone's daylight saving rules cannot be stored in the");
            y += 18;
            line(y, warn, "EEPROM. Standard time only would be saved.");
            y += 20;
        } else {
            line(y, text, "No daylight saving.");
            y += 20;
        }
        y += 8;
        {
            const int64_t now = unixNow();
            const int32_t off = tz::offsetAt(mPick, now);
            char u[32], l[32], k[32];
            tz::formatUnix(now, u, sizeof(u));
            tz::formatUnix(now + (int64_t)off * 60, l, sizeof(l));
            line(y, text, "UTC now:               %s", u);
            y += 20;
            line(y, text, "Local time in %s:  %s", mPick.stdName, l);
            y += 20;
            if (mState == StateSaved) {
                formatKernelLocal(k, sizeof(k));
                line(y, text, "Console clock reads:  %s", k);
                y += 20;
            }
        }
        y += 8;
        if (mState == StateSaved) {
            line(y, 0xff4cd964, "Saved to the EEPROM.");
        } else {
            line(y, theme::getTextDisabledColor(), "Writes the time zone fields of the EEPROM.");
            drawing::drawBitmapString(context::getBitmapFontSmall(), "\xC2\xA1 Save", theme::getFooterTextColor(), 40, theme::getFooterY());
        }
    }
    drawing::drawBitmapStringAligned(context::getBitmapFontSmall(), "\xC2\xA2 Back", theme::getFooterTextColor(), horizAlignmentRight, 40,
        theme::getFooterY(), 640);
}
