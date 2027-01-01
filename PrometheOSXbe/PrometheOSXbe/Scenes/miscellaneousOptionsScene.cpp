#include "miscellaneousOptionsScene.h"
#include "sceneManager.h"

#include "../temperatureManager.h"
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

miscellaneousOptionsScene::miscellaneousOptionsScene() {
    mSelectedControl = 0;
}

void miscellaneousOptionsScene::update() {
    // Exit Action

    if (inputManager::buttonPressed(JoystickButtonB)) {
        sceneManager::popScene();
        return;
    }

    int32_t itemCount = 3;
    if (context::getModchip()->getSupportInfo(true).supportsLed == false) {
        itemCount = itemCount - 1;
    }

    // Down Actions

    if (inputManager::buttonPressed(JoystickButtonDpadDown)) {
        mSelectedControl = mSelectedControl < (itemCount - 1) ? mSelectedControl + 1 : 0;
    }

    // Up Actions

    if (inputManager::buttonPressed(JoystickButtonDpadUp)) {
        mSelectedControl = mSelectedControl > 0 ? mSelectedControl - 1 : (itemCount - 1);
    }

    // Left Trigger

    if (inputManager::buttonPressed(JoystickButtonLeftTrigger) || inputManager::buttonPressed(JoystickButtonX)) {
        int index = 0;

        if (mSelectedControl == index) {
            uint8_t minFanSpeed = settingsManager::getMinFanSpeed();
            minFanSpeed = (minFanSpeed >= 10) ? (minFanSpeed - 10) : 100;
            settingsManager::setMinFanSpeed(minFanSpeed);
            temperatureManager::refresh(true);
            return;
        }

        index++;

        if (mSelectedControl == index) {
            uint8_t driveSetup = settingsManager::getDriveSetup();
            driveSetup = (driveSetup > 0) ? (driveSetup - 1) : 3;
            settingsManager::setDriveSetup(driveSetup);
            return;
        }

        if (context::getModchip()->getSupportInfo(true).supportsLed == true) {
            index++;

            if (mSelectedControl == index) {
                uint8_t ledColor = settingsManager::getLedColor();
                ledColor = (ledColor >= 1) ? (ledColor - 1) : 7;
                settingsManager::setLedColor(ledColor);
                context::getModchip()->setLedColor(ledColor);
                return;
            }
        }
    }

    // Right Trigger

    if (inputManager::buttonPressed(JoystickButtonRightTrigger) || inputManager::buttonPressed(JoystickButtonY)) {
        int index = 0;

        if (mSelectedControl == index) {
            uint8_t minFanSpeed = settingsManager::getMinFanSpeed();
            minFanSpeed = (minFanSpeed >= 100) ? 0 : (minFanSpeed + 10);
            settingsManager::setMinFanSpeed(minFanSpeed);
            temperatureManager::refresh(true);
            return;
        }

        index++;

        if (mSelectedControl == index) {
            uint8_t driveSetup = settingsManager::getDriveSetup();
            driveSetup = (driveSetup >= 3) ? 0 : (driveSetup + 1);
            settingsManager::setDriveSetup(driveSetup);
            return;
        }

        if (context::getModchip()->getSupportInfo(true).supportsLed == true) {
            index++;

            if (mSelectedControl == index) {
                uint8_t ledColor = settingsManager::getLedColor();
                ledColor = (ledColor >= 7) ? 0 : (ledColor + 1);
                settingsManager::setLedColor(ledColor);
                context::getModchip()->setLedColor(ledColor);
                return;
            }
        }
    }
}

void miscellaneousOptionsScene::render() {
    component::panel(theme::getPanelFillColor(), theme::getPanelStrokeColor(), 16, 16, 688, 448);
    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(), "Miscellaneous Options...",
        theme::getHeaderTextColor(), theme::getHeaderAlign(), 40, theme::getHeaderY(), 640);

    const char* ledColors[] = {"Off", "Red", "Green", "Yellow", "Blue", "Purple", "Turquoise", "White"};
    const char* driveModes[] = {"HDD & DVD", "HDD & No DVD (Legacy)", "HDD & No DVD (Modern)", "Dual HDD"};

    uint8_t fanSpeed = settingsManager::getMinFanSpeed();
    char* fanSpeedStr = stringUtility::formatString("%i%%", fanSpeed);
    char* minFanSpeed = stringUtility::formatString("Min Fan Speed: %s", fanSpeed == 0 ? "Auto" : fanSpeedStr);
    char* driveSetup = stringUtility::formatString("Drive Setup: %s", driveModes[settingsManager::getDriveSetup()]);
    char* ledColor = stringUtility::formatString("LED Color: %s", ledColors[settingsManager::getLedColor()]);

    pointerVector<char*>* menuItems = new pointerVector<char*>(false);
    menuItems->add(strdup(minFanSpeed));
    menuItems->add(strdup(driveSetup));

    if (context::getModchip()->getSupportInfo(true).supportsLed == true) {
        menuItems->add(strdup(ledColor));
    }

    component::menuList(menuItems, mSelectedControl);

    free(fanSpeedStr);
    free(ledColor);
    free(driveSetup);
    free(minFanSpeed);

    delete (menuItems);

    drawing::drawBitmapString(context::getBitmapFontSmall(), "\xC2\xA3\xC2\xA4 or \xC2\xB2\xC2\xB3 Change Value",
        theme::getFooterTextColor(), 40, theme::getFooterY());
    drawing::drawBitmapStringAligned(context::getBitmapFontSmall(), "\xC2\xA2 Back", theme::getFooterTextColor(),
        horizAlignmentRight, 40, theme::getFooterY(), 640);
}
