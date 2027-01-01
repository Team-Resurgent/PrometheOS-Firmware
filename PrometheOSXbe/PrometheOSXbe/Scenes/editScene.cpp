#include "editScene.h"
#include "sceneManager.h"
#include "audioSettingsScene.h"
#include "videoSettingsScene.h"
#include "mainScene.h"

#include "../context.h"
#include "../drawing.h"
#include "../component.h"
#include "../ssfn.h"
#include "../inputManager.h"
#include "../settingsManager.h"
#include "../stringUtility.h"
#include "../alignment.h"
#include "../theme.h"

editScene::editScene() {
    mSelectedControl = 0;
    mBanks = settingsManager::getBankInfos(false);
    mBankId = 0;
}

editScene::~editScene() {
    delete (mBanks);
}

void editScene::update() {
    // Exit Action

    if (inputManager::buttonPressed(JoystickButtonB)) {
        sceneManager::popScene(sceneResultCancelled);
        return;
    }

    // Select Actions

    if (inputManager::buttonPressed(JoystickButtonA)) {
        for (uint32_t i = 0; i < mBanks->count(); i++) {
            if (mSelectedControl != i) {
                continue;
            }
            mBankId = (uint8_t)i;
            sceneManager::popScene(sceneResultDone);
            return;
        }
    }

    // Down Actions

    if (inputManager::buttonPressed(JoystickButtonDpadDown)) {
        mSelectedControl = mSelectedControl < (int)(mBanks->count() - 1) ? mSelectedControl + 1 : 0;
    }

    // Up Actions

    if (inputManager::buttonPressed(JoystickButtonDpadUp)) {
        mSelectedControl = mSelectedControl > 0 ? mSelectedControl - 1 : (int)(mBanks->count() - 1);
    }
}

void editScene::render() {
    component::bankPicker("Please select a bank to edit...", mBanks, mSelectedControl);
}

uint8_t editScene::getBankId() {
    return mBankId;
}
