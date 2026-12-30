#include "timeScene.h"
#include "sceneManager.h"

#include "../context.h"
#include "../drawing.h"
#include "../component.h"
#include "../inputManager.h"
#include "../settingsManager.h"
#include "../stringUtility.h"
#include "../xboxConfig.h"
#include "../theme.h"
#include "../rtcManager.h"
#include "../ntpClient.h"
#include "../tzParser.h"

#include <stdio.h>

namespace {
const int lineHeight = 18;

int64_t localSecs(const rtcDateTime& t) { // wall clock as seconds since 1970
    return tz::detail::daysFromCivil(2000 + t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.min * 60 + t.sec;
}

// UTC Unix time to local
int64_t unixToLocalSecs(uint64_t unixSec) {
    FILETIME utc, local;
    uint64_t t = (unixSec + 11644473600ULL) * 10000000ULL;
    utc.dwLowDateTime = (DWORD)t;
    utc.dwHighDateTime = (DWORD)(t >> 32);
    FileTimeToLocalFileTime(&utc, &local);
    uint64_t l = ((uint64_t)local.dwHighDateTime << 32) | local.dwLowDateTime;
    return (int64_t)(l / 10000000ULL) - 11644473600LL;
}
} // namespace

timeScene::timeScene() {
    mSelectedControl = 0;
    mRtcReadAt = 0;
    mRtcLocalSecs = 0;
    mRtcValid = false;
}

// rows: Date/Time, [X-RTC Enabled], Time Zone, NTP
int timeScene::itemCount() const {
    return xboxConfig::getHasXRtc() ? 4 : 3;
}

void timeScene::update() {
    if (inputManager::buttonPressed(JoystickButtonB)) {
        sceneManager::popScene();
        return;
    }

    const bool hasRtc = xboxConfig::getHasXRtc();
    const int count = itemCount();
    const int rtcEnableRow = hasRtc ? 1 : -1;
    const int zoneRow = hasRtc ? 2 : 1;
    const int ntpRow = hasRtc ? 3 : 2;

    if (inputManager::buttonPressed(JoystickButtonDpadDown)) {
        mSelectedControl = mSelectedControl < count - 1 ? mSelectedControl + 1 : 0;
    }
    if (inputManager::buttonPressed(JoystickButtonDpadUp)) {
        mSelectedControl = mSelectedControl > 0 ? mSelectedControl - 1 : count - 1;
    }

    const bool toggle = inputManager::buttonPressed(JoystickButtonLeftTrigger) || inputManager::buttonPressed(JoystickButtonRightTrigger) ||
                        inputManager::buttonPressed(JoystickButtonX) || inputManager::buttonPressed(JoystickButtonY) ||
                        inputManager::buttonPressed(JoystickButtonA);

    if (mSelectedControl == 0 && inputManager::buttonPressed(JoystickButtonA)) {
        sceneManager::pushScene(sceneItemDateTimeScene);
    } else if (mSelectedControl == rtcEnableRow && toggle) {
        settingsManager::setRtcEnable(!settingsManager::getRtcEnable());
    } else if (mSelectedControl == zoneRow && inputManager::buttonPressed(JoystickButtonA)) {
        sceneManager::pushScene(sceneItemTimeZoneScene);
    } else if (mSelectedControl == ntpRow && toggle) {
        settingsManager::setNtpEnable(!settingsManager::getNtpEnable());
    }
}

void timeScene::render() {
    component::panel(theme::getPanelFillColor(), theme::getPanelStrokeColor(), 16, 16, 688, 448);
    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(), "Time", theme::getHeaderTextColor(), theme::getHeaderAlign(), 40,
        theme::getHeaderY(), 640);

    const bool hasRtc = xboxConfig::getHasXRtc();
    const bool doRtc = settingsManager::getRtcEnable() == true && hasRtc;

    char* rtcEnable = stringUtility::formatString("X-RTC Enabled: %s", settingsManager::getRtcEnable() ? "Yes" : "No");
    char* ntpEnable = stringUtility::formatString("Auto Set Date/Time via NTP: %s", settingsManager::getNtpEnable() ? "Yes" : "No");

    pointerVector<char*>* menuItems = new pointerVector<char*>(false);
    menuItems->add(strdup(doRtc ? "X-RTC..." : "Date Time..."));
    if (hasRtc)
        menuItems->add(strdup(rtcEnable));
    menuItems->add(strdup("Time Zone..."));
    menuItems->add(strdup(ntpEnable));

    const int32_t rows = (int32_t)menuItems->count();
    int32_t yPos = (int32_t)(context::getBufferHeight() - ((rows * 40) - 10)) / 2 + theme::getCenterOffset() - 24;
    if (yPos < (int32_t)theme::getHeaderY() + 40)
        yPos = (int32_t)theme::getHeaderY() + 40;
    for (int32_t i = 0; i < rows; i++) {
        component::button(mSelectedControl == i, false, menuItems->get(i), 153, yPos, 402, 30);
        yPos += 40;
    }

    free(rtcEnable);
    free(ntpEnable);
    delete (menuItems);

    // clocks
    struct ClockRow {
        char label[16];
        char value[64];
        char note[48];
    } rows3[3];
    int lineCount = 0;
    memset(rows3, 0, sizeof(rows3));

    rtcDateTime consoleNow = rtcManager::getXboxDateTime();
    const int64_t consoleSecs = localSecs(consoleNow);
    snprintf(rows3[lineCount].label, sizeof(rows3[0].label), "Console:");
    tz::formatUnix(consoleSecs, rows3[lineCount].value, sizeof(rows3[0].value));
    lineCount++;

    if (hasRtc) {
        DWORD now = GetTickCount();
        if (!mRtcValid || now - mRtcReadAt >= 1000) { // read once a second
            mRtcLocalSecs = localSecs(rtcManager::getDateTime());
            mRtcReadAt = now;
            mRtcValid = true;
        }
        snprintf(rows3[lineCount].label, sizeof(rows3[0].label), "X-RTC:");
        tz::formatUnix(mRtcLocalSecs, rows3[lineCount].value, sizeof(rows3[0].value));
        lineCount++;
    }

    uint64_t syncUnix = 0;
    int32_t correctionMs = 0;
    snprintf(rows3[lineCount].label, sizeof(rows3[0].label), "NTP:");
    if (settingsManager::getNtpEnable() == false) {
        snprintf(rows3[lineCount].value, sizeof(rows3[0].value), "off");
    } else if (ntpClient::getStatus() == ntpClient::StatusSynced && ntpClient::getLastSync(&syncUnix, &correctionMs)) {
        tz::formatUnix(unixToLocalSecs(syncUnix), rows3[lineCount].value, sizeof(rows3[0].value));
        const int absMs = correctionMs < 0 ? -correctionMs : correctionMs;
        if (absMs >= 600000)
            snprintf(rows3[lineCount].note, sizeof(rows3[0].note), "(sync'd)");
        else if (absMs < 1000)
            snprintf(rows3[lineCount].note, sizeof(rows3[0].note), "(clock was %d ms off)", absMs);
        else
            snprintf(rows3[lineCount].note, sizeof(rows3[0].note), "(clock was %d s off)", (absMs + 500) / 1000);
    } else {
        snprintf(rows3[lineCount].value, sizeof(rows3[0].value), "%s", ntpClient::getStatusText());
    }
    lineCount++;

    // fixed column widths so nothing moves as the text changes
    int labelW = 0, dateW = 0, h = 0, w = 0;
    static const char* const labels[3] = {"Console:", "X-RTC:", "NTP:"};
    for (int i = 0; i < 3; i++) {
        drawing::measureBitmapString(context::getBitmapFontSmall(), labels[i], &w, &h);
        if (w > labelW)
            labelW = w;
    }
    drawing::measureBitmapString(context::getBitmapFontSmall(), "0000-00-00 00:00:00", &dateW, &h);
    const int gap = 14;
    const int x0 = 153;

    const int32_t footerY = (int32_t)theme::getFooterY();
    const int32_t blockTop = yPos + 4;
    int fit = (footerY - 6 - blockTop) / lineHeight;
    if (fit > lineCount)
        fit = lineCount;
    for (int i = 0; i < fit; i++) {
        const int y = blockTop + i * lineHeight;
        drawing::drawBitmapString(context::getBitmapFontSmall(), rows3[i].label, theme::getTextColor(), x0, y);
        drawing::drawBitmapString(context::getBitmapFontSmall(), rows3[i].value, theme::getTextColor(), x0 + labelW + gap, y);
        if (rows3[i].note[0])
            drawing::drawBitmapString(context::getBitmapFontSmall(), rows3[i].note, theme::getTextColor(), x0 + labelW + gap + dateW + gap, y);
    }

    drawing::drawBitmapString(context::getBitmapFontSmall(), "\xC2\xA1 Select / Toggle", theme::getFooterTextColor(), 40, footerY);
    drawing::drawBitmapStringAligned(context::getBitmapFontSmall(), "\xC2\xA2 Back", theme::getFooterTextColor(), horizAlignmentRight, 40,
        footerY, 640);
}
