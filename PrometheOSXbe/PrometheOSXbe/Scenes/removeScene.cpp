#include "removeScene.h"
#include "sceneManager.h"
#include "audioSettingsScene.h"
#include "videoSettingsScene.h"

#include "../context.h"
#include "../drawing.h"
#include "../component.h"
#include "../ssfn.h"
#include "../inputManager.h"
#include "../settingsManager.h"
#include "../stringUtility.h"
#include "../alignment.h"
#include "../theme.h"

removeScene::removeScene() {
    mSelectedControl = 0;
    mBanks = settingsManager::getBankInfos(false);
}

removeScene::~removeScene() {
    delete (mBanks);
}

void removeScene::update() {
    // Back Action

    if (inputManager::buttonPressed(JoystickButtonB)) {
        sceneManager::popScene();
        return;
    }

    // Select Actions

    if (inputManager::buttonPressed(JoystickButtonA)) {
        for (uint32_t i = 0; i < mBanks->count(); i++) {
            if (mSelectedControl != i) {
                continue;
            }
            bankDetails* bank = mBanks->get(i);
            settingsManager::deleteBank(bank->id);
            mBanks->remove(i);
            mSelectedControl = max(min(mSelectedControl, (int)mBanks->count() - 1), 0);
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

void removeScene::render() {
    component::bankPicker("Please select a bank to remove...", mBanks, mSelectedControl);
}
