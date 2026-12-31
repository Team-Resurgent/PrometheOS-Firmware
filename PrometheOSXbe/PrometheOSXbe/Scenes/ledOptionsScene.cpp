#include "ledOptionsScene.h"
#include "sceneManager.h"

#include "../utils.h"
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

ledOptionsScene::ledOptionsScene() {
    mSelectedControl = 0;

    utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STATUS_PF);
    uint8_t statusFormat = utils::ioInputByte(MODXO_REGISTER_NVM_CONFIG_VAL);
    utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STATUS_BRIGHTNESS);
    uint8_t statusBrightness = utils::ioInputByte(MODXO_REGISTER_NVM_CONFIG_VAL);
    utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STRIP1_PF);
    uint8_t stripFormat = utils::ioInputByte(MODXO_REGISTER_NVM_CONFIG_VAL);

    mStatusFormat = min(statusFormat, MODXO_PIXEL_FORMAT_GBR);
    mStatusBrightness = utils::roundl(statusBrightness / 2.55f);
    mStripFormat = min(stripFormat, MODXO_PIXEL_FORMAT_GBR);
}

#define BRIGHTNESS_STEP 5
void ledOptionsScene::update() {
    // Exit Action

    if (inputManager::buttonPressed(JoystickButtonB)) {
        settingsManager::loadSettings();
        sceneManager::popScene();
        return;
    }

    // Down Actions

    if (inputManager::buttonPressed(JoystickButtonDpadDown)) {
        mSelectedControl = mSelectedControl < 2 ? mSelectedControl + 1 : 0;
    }

    // Up Actions

    if (inputManager::buttonPressed(JoystickButtonDpadUp)) {
        mSelectedControl = mSelectedControl > 0 ? mSelectedControl - 1 : 2;
    }

    // Left Trigger

    if (inputManager::buttonPressed(JoystickButtonLeftTrigger) || inputManager::buttonPressed(JoystickButtonX)) {
        if (mSelectedControl == 0) {
            mStatusFormat = mStatusFormat > 0 ? (mStatusFormat - 1) : MODXO_PIXEL_FORMAT_GBR;
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STATUS_PF);
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_VAL, mStatusFormat);
        } else if (mSelectedControl == 1) {
            mStatusBrightness = mStatusBrightness - (mStatusBrightness % BRIGHTNESS_STEP);
            mStatusBrightness = mStatusBrightness > 0 ? (mStatusBrightness - BRIGHTNESS_STEP) : 100;
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STATUS_BRIGHTNESS);
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_VAL, (uint8_t)(mStatusBrightness * 2.55f));
        } else if (mSelectedControl == 2) {
            mStripFormat = mStripFormat > 0 ? (mStripFormat - 1) : MODXO_PIXEL_FORMAT_GBR;
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STRIP1_PF);
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_VAL, mStripFormat);
        }
    }

    // Right Trigger

    if (inputManager::buttonPressed(JoystickButtonRightTrigger) || inputManager::buttonPressed(JoystickButtonY)) {
        if (mSelectedControl == 0) {
            mStatusFormat = (mStatusFormat < MODXO_PIXEL_FORMAT_GBR) ? mStatusFormat + 1 : 0;
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STATUS_PF);
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_VAL, mStatusFormat);
        } else if (mSelectedControl == 1) {
            mStatusBrightness = mStatusBrightness - (mStatusBrightness % BRIGHTNESS_STEP);
            mStatusBrightness = (mStatusBrightness < 100) ? mStatusBrightness + BRIGHTNESS_STEP : 0;
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STATUS_BRIGHTNESS);
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_VAL, (uint8_t)(mStatusBrightness * 2.55f));
        } else if (mSelectedControl == 2) {
            mStripFormat = (mStripFormat < MODXO_PIXEL_FORMAT_GBR) ? mStripFormat + 1 : 0;
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_SEL, MODXO_NVM_REGISTER_RGB_STRIP1_PF);
            utils::ioOutputByte(MODXO_REGISTER_NVM_CONFIG_VAL, mStripFormat);
        }
    }
}

void ledOptionsScene::render() {
    component::panel(theme::getPanelFillColor(), theme::getPanelStrokeColor(), 16, 16, 688, 448);
    drawing::drawBitmapStringAligned(context::getBitmapFontMedium(), "LED Options...", theme::getHeaderTextColor(),
        theme::getHeaderAlign(), 40, theme::getHeaderY(), 640);

    pointerVector<char*>* menuItems = new pointerVector<char*>(false);

    char* pixel_formats[] = {"GRB", "RGB", "BRG", "RBG", "BGR", "GBR"};

    menuItems->add(stringUtility::formatString("Status Pixel Format: %s", pixel_formats[mStatusFormat]));
    menuItems->add(stringUtility::formatString("Status Brightness: %i%%", mStatusBrightness));
    menuItems->add(stringUtility::formatString("Strip Pixel Format: %s", pixel_formats[mStripFormat]));

    component::menuList(menuItems, mSelectedControl);

    delete (menuItems);

    char* options = stringUtility::formatString("\xC2\xA3\xC2\xA4 or \xC2\xB2\xC2\xB3 Change Value");
    drawing::drawBitmapString(
        context::getBitmapFontSmall(), options, theme::getFooterTextColor(), 40, theme::getFooterY());
    free(options);
    drawing::drawBitmapStringAligned(context::getBitmapFontSmall(), "\xC2\xA2 Back", theme::getFooterTextColor(),
        horizAlignmentRight, 40, theme::getFooterY(), 640);
}
