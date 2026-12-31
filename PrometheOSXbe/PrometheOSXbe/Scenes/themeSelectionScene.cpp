#include "themeSelectionScene.h"
#include "sceneManager.h"

#include "../context.h"
#include "../drawing.h"
#include "../component.h"
#include "../ssfn.h"
#include "../inputManager.h"
#include "../settingsManager.h"
#include "../stringUtility.h"
#include "../xboxConfig.h"
#include "../theme.h"
#include "../fileSystem.h"

themeSelectionScene::themeSelectionScene(Kind kind) {
    mKind = kind;
    mMenuItems = new pointerVector<char*>(false);
    mMenuItems->add(strdup("Random"));
    mMenuItems->add(strdup(kind == KindSkin ? "Default" : "None"));

    char* currentName = kind == KindSkin ? settingsManager::getSkinName() : settingsManager::getSoundPackName();
    mSelectedControl = stringUtility::equals(currentName, "*", false) == true ? 0 : 1;

    pointerVector<char*>* names = kind == KindSkin ? theme::getSkins() : theme::getSoundPacks();
    if (names != NULL) {
        for (uint32_t i = 0; i < names->count(); i++) {
            char* name = strdup(names->get(i));
            mMenuItems->add(name);
            if (stringUtility::equals(name, currentName, true) == true) {
                mSelectedControl = i + 2;
            }
        }
    }
    delete (names);

    free(currentName);
}

themeSelectionScene::~themeSelectionScene() {
    delete (mMenuItems);
}

// "*" = random, "" = none/default, otherwise a folder name
void themeSelectionScene::apply(const char* name) {
    if (mKind == KindSkin) {
        theme::loadSkin((char*)name);
        settingsManager::setSkinName(name);
    } else {
        theme::loadSoundPack((char*)name);
        settingsManager::setSoundPackName(name);
    }
}

void themeSelectionScene::update() {
    // Exit Action

    if (inputManager::buttonPressed(JoystickButtonB)) {
        sceneManager::popScene();
        return;
    }

    // Select Actions

    if (inputManager::buttonPressed(JoystickButtonA)) {
        if (mSelectedControl == 0) {
            apply("*");
        } else if (mSelectedControl == 1) {
            apply("");
        } else {
            apply(mMenuItems->get(mSelectedControl));
        }
    }

    // Down Actions

    if (inputManager::buttonPressed(JoystickButtonDpadDown)) {
        mSelectedControl = mSelectedControl < (int)(mMenuItems->count() - 1) ? mSelectedControl + 1 : 0;
    }

    // Up Actions

    if (inputManager::buttonPressed(JoystickButtonDpadUp)) {
        mSelectedControl = mSelectedControl > 0 ? mSelectedControl - 1 : (int)(mMenuItems->count() - 1);
    }
}

void themeSelectionScene::render() {
    component::panel(theme::getPanelFillColor(), theme::getPanelStrokeColor(), 16, 16, 688, 448);
    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(),
        mKind == KindSkin ? "Select Skin option..." : "Select Sound Pack option...", theme::getHeaderTextColor(),
        theme::getHeaderAlign(), 40, theme::getHeaderY(), 640);

    component::menuList(mMenuItems, mSelectedControl);

    drawing::drawBitmapString(
        context::getBitmapFontSmall(), "\xC2\xA1 Select", theme::getFooterTextColor(), 40, theme::getFooterY());
    drawing::drawBitmapStringAligned(context::getBitmapFontSmall(), "\xC2\xA2 Back", theme::getFooterTextColor(),
        horizAlignmentRight, 40, theme::getFooterY(), 640);
}
