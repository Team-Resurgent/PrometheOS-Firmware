#ifndef TOOLS

#include "ramTestScene.h"
#include "sceneManager.h"

#include "../component.h"
#include "../context.h"
#include "../drawing.h"
#include "../inputManager.h"
#include "../theme.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace {
// Board side of each chip: stock sites are the lower rank, added sites the upper
const char* const lowerSide[4] = {"bottom", "top", "top", "bottom"};
const char* const upperSide[4] = {"top", "bottom", "bottom", "top"};

const uint32_t colorGreen = 0xff4cd964;
const uint32_t colorRed = 0xffff5a5a;
const uint32_t colorAmber = 0xffffc83c;
const uint32_t colorGrey = 0xff909090;

const int colLabelX = 56;
const int colUpperX = 200;
const int colLowerX = 440;

float luminance(uint32_t color) {
    float result = 0;
    const float weight[3] = {0.2126f, 0.7152f, 0.0722f};
    for (int i = 0; i < 3; i++) {
        const float value = (float)((color >> (16 - i * 8)) & 0xff) / 255.0f;
        result += weight[i] * value * value;
    }
    return result;
}

float contrast(uint32_t a, uint32_t b) {
    const float first = luminance(a);
    const float second = luminance(b);
    return first > second ? (first + 0.05f) / (second + 0.05f) : (second + 0.05f) / (first + 0.05f);
}

// Color behind unboxed text. A see through panel shows the skin, so go by its text color.
uint32_t panelBackground() {
    const uint32_t fill = theme::getPanelFillColor();
    if ((fill >> 24) >= 128) {
        return fill & 0xffffff;
    }
    return luminance(theme::getTextColor()) > 0.25f ? 0x000000 : 0xffffff;
}

uint32_t rowBackground() {
    const uint32_t fill = theme::getTextPanelHoverFillColor();
    const uint32_t behind = panelBackground();
    const uint32_t alpha = fill >> 24;
    uint32_t result = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        result |= ((((fill >> shift) & 0xff) * alpha + ((behind >> shift) & 0xff) * (255 - alpha)) / 255) << shift;
    }
    return result;
}

// Falls back to white or black when the skin would hide the color
uint32_t readable(uint32_t color, uint32_t background) {
    if (contrast(color, background) >= 3.0f) {
        return color;
    }
    return contrast(0xffffffff, background) >= contrast(0xff000000, background) ? 0xffffffff : 0xff000000;
}

struct Status {
    uint32_t color;
    char text[64];
};

Status status(uint32_t color, const char* format, ...) {
    Status result;
    result.color = color;
    va_list args;
    va_start(args, format);
    vsnprintf(result.text, sizeof(result.text), format, args);
    va_end(args);
    return result;
}

void put(int x, int y, uint32_t color, const char* format, ...) {
    char buffer[128];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    drawing::drawBitmapString(context::getBitmapFontSmall(), buffer, color, x, y);
}

void putCentered(int y, uint32_t color, const char* format, ...) {
    char buffer[128];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    drawing::drawBitmapStringAligned(
        context::getBitmapFontSmall(), buffer, color, horizAlignmentCenter, 40, y, 640);
}

void box(int y, int height, const char* format, ...) {
    char buffer[160];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    component::textBox(buffer, false, false, horizAlignmentCenter, 40, y, 640, height, false, false, false);
}

Status upperStatus(const ramTest::Result& r, int chip, bool running) {
    if (r.chipBad[chip] != 0) {
        return status(colorRed, r.chipAborted[chip] ? "FAIL %u+ @0x%08X (stopped early)" : "FAIL %u @0x%08X",
            (unsigned)r.chipBad[chip], (unsigned)r.chipFirst[chip]);
    }
    if (r.chipDone[chip]) {
        return status(colorGreen, "OK");
    }
    if (running && r.phase == ramTest::PhaseChunks && (unsigned)chip == r.chip) {
        return status(colorAmber, "testing %u%%", (unsigned)((r.chunksDone % r.rangeMB) * 100 / r.rangeMB));
    }
    return status(colorGrey, "waiting");
}

Status lowerStatus(const ramTest::Result& r, int chip, bool running) {
    if (r.lowBad[chip] != 0) {
        return status(colorRed, "FAIL %u @0x%08X (%s)", (unsigned)r.lowBad[chip], (unsigned)r.lowFirst[chip],
            lowerSide[chip]);
    }
    if (r.lowStepsDone >= r.lowSteps) {
        if (r.lowTestedKB >= 1024) {
            return status(colorGreen, "OK (%s)", lowerSide[chip]);
        }
        return status(colorAmber, "only %uKB free", (unsigned)r.lowTestedKB);
    }
    if (running && r.phase == ramTest::PhaseLower) {
        return status(colorAmber, "testing...");
    }
    return status(colorGrey, "waiting");
}

Status addressStatus(const ramTest::Result& r, bool running) {
    if (!r.addrDone) {
        return running && r.phase == ramTest::PhaseAddress ? status(colorAmber, "testing...")
                                                           : status(colorGrey, "waiting");
    }
    if (r.addrBadMask == 0) {
        return status(colorGreen, "OK");
    }
    Status result = status(colorRed, "FAIL at");
    size_t length = strlen(result.text);
    int listed = 0;
    for (int k = 0; k < 32; k++) {
        if ((r.addrBadMask & (1u << k)) == 0) {
            continue;
        }
        if (listed++ == 8) { // more would not fit the row
            snprintf(result.text + length, sizeof(result.text) - length, " ...");
            break;
        }
        length += snprintf(result.text + length, sizeof(result.text) - length, k == 31 ? " +0" : " A%d", k);
    }
    return result;
}

Status holdStatus(const ramTest::Result& r, bool running) {
    if (r.holdBad != 0) {
        return status(colorRed, "FAIL %u @0x%08X", (unsigned)r.holdBad, (unsigned)r.holdFirst);
    }
    if (r.holdTotal != 0 && r.holdDone >= r.holdTotal) {
        return status(colorGreen, "OK");
    }
    if (running && r.phase == ramTest::PhaseHold) {
        return status(colorAmber, "testing %u / %u", (unsigned)r.holdDone + 1, (unsigned)r.holdTotal);
    }
    return status(colorGrey, "waiting");
}

void statusRow(int y, const char* label, const Status& st) {
    component::textBox("", false, false, horizAlignmentLeft, 40, y, 640, 28, false, false, false);
    put(colLabelX, y + 4, readable(theme::getTextPanelTextColor(), rowBackground()), "%s", label);
    put(colUpperX, y + 4, readable(st.color, rowBackground()), "%s", st.text);
}
} // namespace

ramTestScene::ramTestScene() {
    mState = StateDetect;
    mThorough = false;
    mSelectedControl = 0;
    mDelay = 3;
    memset(&mInstalled, 0, sizeof(mInstalled));
}

ramTestScene::~ramTestScene() {
    ramTest::end();
}

void ramTestScene::update() {
    if (inputManager::buttonPressed(JoystickButtonB)) {
        ramTest::end(); // stops a running test
        if (mState == StateDetect || mState == StateReady) {
            sceneManager::popScene();
        } else {
            mState = StateReady;
        }
        return;
    }

    if (mState == StateDetect) {
        if (--mDelay <= 0) {
            mInstalled = ramTest::detect();
            mState = StateReady;
        }
    } else if (mState == StateReady) {
        if (inputManager::buttonPressed(JoystickButtonDpadDown) || inputManager::buttonPressed(JoystickButtonDpadUp)) {
            mSelectedControl = mSelectedControl == 0 ? 1 : 0;
        }
        if (inputManager::buttonPressed(JoystickButtonA) && canTest()) {
            mThorough = mSelectedControl == 1;
            mState = StateStarting;
            mDelay = 3;
        }
    } else if (mState == StateStarting) {
        if (--mDelay <= 0) {
            mState = ramTest::begin(mThorough) ? StateRunning : StateUnavailable;
        }
    } else if (mState == StateRunning) {
        // One step per frame
        if (!ramTest::step()) {
            ramTest::end();
            mState = StateDone;
        }
    }
}

bool ramTestScene::canTest() const {
    return ramTest::info().testable && mInstalled.upper != ramTest::UpperAbsent &&
           mInstalled.upper != ramTest::UpperUnknown;
}

void ramTestScene::renderReady(int y) {
    const ramTest::Installed& d = mInstalled;
    if (d.rankMB == 0) {
        box(y, 28, "Visible RAM: %uMB", (unsigned)d.visibleMB);
        box(y + 32, 44, "Nothing to test");
        return;
    }

    box(y, 28, "Installed RAM: %uMB", (unsigned)d.installedMB);
    y += 32;
    box(y, 28, "%u chips, %u Mbit each (%uMB per rank, %u rank%s)", (unsigned)d.chips, (unsigned)d.rankMB * 2,
        (unsigned)d.rankMB, (unsigned)d.ranks, d.ranks == 1 ? "" : "s");
    y += 32;
    box(y, 28, "Initialized at boot: %uMB%s", (unsigned)d.visibleMB,
        d.visibleMB < d.installedMB ? " (upper rank not initialized)" : "");
    y += 32;

    if (d.upper == ramTest::UpperAbsent) {
        putCentered(y + 4, colorAmber, "No upper rank installed: nothing more to test");
    } else if (d.upper == ramTest::UpperNoResponse) {
        putCentered(y + 4, colorRed, "Upper rank: no chip answered (missing or dead)");
    } else if (d.upper == ramTest::UpperPartial) {
        putCentered(y + 4, colorRed, "Upper rank: only %u of 4 chips answered", (unsigned)d.upperChipsOk);
    } else if (d.upper == ramTest::UpperUnknown) {
        putCentered(y + 4, colorAmber, "Could not probe the upper rank");
    } else if (d.upper == ramTest::UpperNone) {
        putCentered(y + 4, colorAmber, "Every rank is initialized: nothing to test");
    }
    y += 32;

    if (!canTest()) {
        return;
    }
    const ramTest::Info info = ramTest::info();
    char label[96];
    snprintf(label, sizeof(label), "Quick test: %u to %uMB (upper rank)", (unsigned)info.startMB,
        (unsigned)info.endMB);
    component::button(mSelectedControl == 0, false, label, 40, y, 640, 36);
    component::button(mSelectedControl == 1, false,
        "Extended test: patterns, address lines, hold check, lower sample", 40, y + 42, 640, 36);
    drawing::drawBitmapString(
        context::getBitmapFontSmall(), "\xC2\xA1 Select", theme::getFooterTextColor(), 40, theme::getFooterY());
}

void ramTestScene::renderRun(int y) {
    const ramTest::Result& r = ramTest::result();
    const bool running = mState == StateRunning;

    bool bad = r.guardFailed || r.guardWrong != 0 || r.mapFailures != 0 || r.addrBadMask != 0 || r.holdBad != 0;
    for (int i = 0; i < 4; i++) {
        bad = bad || r.chipBad[i] != 0 || r.lowBad[i] != 0;
    }
    const bool ok = !running && ramTest::passed();
    const uint32_t verdictColor = ok ? colorGreen : (bad ? colorRed : colorAmber);

    uint32_t percent = r.stepsTotal != 0 ? (r.stepsDone * 100) / r.stepsTotal : 0;
    if (!running && (ok || bad)) {
        percent = 100;
    }

    char label[96];
    if (!running) {
        snprintf(label, sizeof(label), "%u%%", (unsigned)percent);
    } else if (r.phase == ramTest::PhaseAddress) {
        snprintf(label, sizeof(label), "Address lines...");
    } else if (r.phase == ramTest::PhaseLower) {
        snprintf(label, sizeof(label), "Lower rank free RAM %u / %uMB (all chips)", (unsigned)r.lowTestedKB / 1024,
            (unsigned)r.startMB);
    } else if (r.phase == ramTest::PhaseHold) {
        snprintf(label, sizeof(label), "Hold check %u / %u (2 x 0.5 s per 16MB)", (unsigned)r.holdDone + 1,
            (unsigned)r.holdTotal);
    } else {
        snprintf(label, sizeof(label), "Testing chip %u of 4 @ 0x%08X%s", (unsigned)r.chip + 1, (unsigned)r.curPhys,
            r.thorough ? " (patterns)" : "");
    }

    component::panel(theme::getTextPanelHoverFillColor(), 0, 40, y, 640, 28);
    if (percent != 0) {
        // One stretched texture: drawHorizontalLine would cache a new one for every width
        image* bar = drawing::renderHorizontalLine("ramtest-bar", 0xffffffff, 4, 4);
        drawing::drawImage(bar, running ? theme::getPercentBarFillColor() : verdictColor, 42, y + 2,
            (int)((uint64_t)percent * 636 / 100), 24);
    }
    component::panel(0, theme::getTextPanelStrokeColor(), 40, y, 640, 28);
    put(colLabelX, y + 4, theme::getTextPanelTextColor(), "%s", label);
    y += 40;

    if (r.thorough) {
        put(colUpperX, y - 4, readable(colorGrey, panelBackground()), "Upper rank");
        put(colLowerX, y - 4, readable(colorGrey, panelBackground()), "Lower rank: %u of %uMB",
            (unsigned)r.lowTestedKB / 1024, (unsigned)r.startMB);
        y += 18;
    }
    for (int i = 0; i < 4; i++) {
        char name[24];
        snprintf(name, sizeof(name), "Chip %d (%s)", i + 1, upperSide[i]);
        statusRow(y, name, upperStatus(r, i, running));
        if (r.thorough) {
            const Status st = lowerStatus(r, i, running);
            put(colLowerX, y + 4, readable(st.color, rowBackground()), "%s", st.text);
        }
        y += 32;
    }
    if (r.thorough) {
        statusRow(y, "Address lines", addressStatus(r, running));
        y += 32;
        statusRow(y, "Hold check", holdStatus(r, running));
        y += 32;
    }
    if (r.guardWrong != 0) {
        put(colLabelX, y + 4, readable(colorAmber, panelBackground()),
            "Guard: %u of 16384 words wrong at the start (bad or missing chip?)", (unsigned)r.guardWrong);
        y += 28;
    }

    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(),
        running ? "Testing..." : (ok ? "PASSED" : (bad ? "FAILED" : "INCOMPLETE")),
        running ? theme::getTextColor() : readable(verdictColor, panelBackground()), horizAlignmentCenter, 40, y + 6,
        640);
}

void ramTestScene::render() {
    if (mState == StateDetect) {
        component::statusScreen("RAM Test", "Detecting installed RAM...");
        return;
    }
    if (mState == StateStarting) {
        component::statusScreen("RAM Test", "Testing...");
        return;
    }

    component::panel(theme::getPanelFillColor(), theme::getPanelStrokeColor(), 16, 16, 688, 448);
    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(), "RAM Test", theme::getHeaderTextColor(),
        theme::getHeaderAlign(), 40, theme::getHeaderY(), 640);

    const int y = 84;
    if (mState == StateReady) {
        renderReady(y);
    } else if (mState == StateUnavailable) {
        put(40, y - 4, colorRed,
            ramTest::result().guardFailed ? "FAILED (guard): the upper rank is not decoded (writes hit low RAM)"
                                          : "Not available");
    } else {
        renderRun(y);
    }
    drawing::drawBitmapStringAligned(context::getBitmapFontSmall(), "\xC2\xA2 Back", theme::getFooterTextColor(),
        horizAlignmentRight, 40, theme::getFooterY(), 640);
}

#endif
