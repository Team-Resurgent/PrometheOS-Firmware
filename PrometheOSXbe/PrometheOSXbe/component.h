#pragma once

#include "pointerVector.h"
#include "settingsManager.h"

#include "xboxinternals.h"
#include "alignment.h"

#include <string>

class component {
  public:
    static void panel(uint32_t fill, uint32_t stroke, int x, int y, int width, int height);
    // Centered button list, scrolls after 7 items
    static void menuList(pointerVector<char*>* items, int32_t selected);
    static void button(bool selected, bool active, const char* label, int x, int y, int width, int height);
    // Title, status label and progress box. The scene draws the footer
    static void statusScreen(const char* title, const char* progress);
    // Bank list with Select / Cancel footer
    static void bankPicker(const char* title, pointerVector<bankDetails*>* banks, int32_t selected);
    static void splitButton(bool selected, bool active, const char* label1, int label1Width, const char* label2, int x,
        int y, int width, int height, bool label2RightAlign = false);
    static void splitButtonWithColor(bool selected, bool active, const char* label1, int label1Width, const char* label2,
        uint32_t colorValue, int x, int y, int width, int height, bool label2RightAlign = false);
    static void fileButton(
        bool selected, bool active, bool isFile, const char* label, int x, int y, int width, int height);
    static void ledButton(bool selected, uint8_t ledColor, const char* label, int x, int y, int width, int height);
    static void text(const char* label, bool disabled, horizAlignment hAlign, int x, int y, int width, int height);
    static void textBox(const char* label, bool selected, bool disabled, horizAlignment hAlign, int x, int y, int width,
        int height, bool vAlignTop, bool solidBg, bool extraSmallFont);
    static void textPercentBox(const char* label, bool selected, bool disabled, horizAlignment hAlign, int x, int y,
        int width, int height, bool solidBg, uint32_t percent);
};
