#include "flashUpdate.h"

#include "../modchip.h"
#include "../modchipXenium.h"
#include "../context.h"
#include "../xboxinternals.h"
#include "../stringUtility.h"
#include "../fileSystem.h"
#include "../utils.h"

namespace {
HANDLE mThread;
bool mRecovery;
bool mUpdate;
flashUpdate::flashUpdateData mData;
} // namespace

bool flashUpdate::startThread(bool recovery, bool update, const char* filePath) {
    mRecovery = recovery;
    mUpdate = update;
    memset(&mData, 0, sizeof(flashUpdateData));
    mData.filePath = strdup(filePath);
    mData.currentStep = 0;
    mData.totalSteps = context::getModchip()->getFlashBankCount(mRecovery);

    InitializeCriticalSection(&mData.mutex);

    mThread = CreateThread(0, 0, (LPTHREAD_START_ROUTINE)process, (void*)&mData, 0, NULL);
    if (mThread == NULL) {
        DeleteCriticalSection(&mData.mutex);
        free(mData.filePath);
        return false;
    }
    SetThreadPriority(mThread, THREAD_PRIORITY_NORMAL);
    return true;
}

bool flashUpdate::completed() {
    DWORD exitCode;
    if (GetExitCodeThread(mThread, &exitCode)) {
        if (exitCode != STILL_ACTIVE) {
            return true;
        }
    }
    return false;
}

flashUpdate::flashUpdateResponse flashUpdate::getResponse() {
    flashUpdateResponse response;
    EnterCriticalSection(&mData.mutex);
    response = mData.response;
    LeaveCriticalSection(&mData.mutex);
    return response;
}

void flashUpdate::getProgress(uint32_t& currentStep, uint32_t& totalSteps) {
    EnterCriticalSection(&mData.mutex);
    currentStep = mData.currentStep;
    totalSteps = mData.totalSteps;
    LeaveCriticalSection(&mData.mutex);
}

void flashUpdate::closeThread() {
    CloseHandle(mThread);
    DeleteCriticalSection(&mData.mutex);
    free(mData.filePath);
}

uint64_t WINAPI flashUpdate::process(void* param) {
    flashUpdateData* data = (flashUpdateData*)param;

    setResponse(data, flashUpdateProcessing);

    utils::dataContainer* flashData = NULL;

    uint32_t fileHandle;
    if (fileSystem::fileOpen(data->filePath, fileSystem::FileModeRead, fileSystem::FileSystem, fileHandle)) {
        uint32_t fileSize;
        if (fileSystem::fileSize(fileHandle, fileSize)) {
            char* buffer = (char*)malloc(fileSize);
            uint32_t bytesRead;
            if (fileSystem::fileRead(fileHandle, buffer, fileSize, bytesRead) && bytesRead == fileSize) {
                flashData = new utils::dataContainer(buffer, fileSize, fileSize);
            }
            free(buffer);
        }
        fileSystem::fileClose(fileHandle);
    }

    if (flashData == NULL) {
        setResponse(data, flashUpdateFailedToLoadFile);
        return 0;
    }

    // A 4MB Xenium image for an external programmer (prometheos-xenium-4mb.bin) is in chip order,
    // with the standard 2MB in the upper half. Flash and backups here use the software view, the
    // standard 2MB first. Writing a chip order image as is would erase the bootloader, so swap the
    // halves when the first one is blank and the second is not.
    if (mRecovery == false && flashData->size == (4 * 1024 * 1024) &&
        (context::getModchipType() == modchipTypeXenium4mb || context::getModchipType() == modchipTypeXenium8mb)) {
        const uint32_t half = 2 * 1024 * 1024;
        bool lowerBlank = true;
        bool upperBlank = true;
        for (uint32_t i = 0; i < half; i++) {
            if ((uint8_t)flashData->data[i] != 0xff) {
                lowerBlank = false;
                break;
            }
        }
        for (uint32_t i = half; i < flashData->size; i++) {
            if ((uint8_t)flashData->data[i] != 0xff) {
                upperBlank = false;
                break;
            }
        }
        if (lowerBlank == true && upperBlank == false) {
            utils::debugPrint("Xenium 4MB chip order image, swapping halves\n");
            memcpy(flashData->data, flashData->data + half, half);
            memset(flashData->data + half, 0xff, half);
        }
    }

    // The same for an 8MB chip order image: only the top 2MB (the standard layout) is in use in a fresh one.
    // Software offset = chip offset XOR 0x600000, so swap the outer two 2MB quarters and the inner two.
    if (mRecovery == false && context::getModchipType() == modchipTypeXenium8mb && flashData->size == (8 * 1024 * 1024)) {
        const uint32_t quarter = 2 * 1024 * 1024;
        bool firstBlank = true;
        bool lastBlank = true;
        for (uint32_t i = 0; i < quarter; i++) {
            if ((uint8_t)flashData->data[i] != 0xff) {
                firstBlank = false;
                break;
            }
        }
        for (uint32_t i = 3 * quarter; i < flashData->size; i++) {
            if ((uint8_t)flashData->data[i] != 0xff) {
                lastBlank = false;
                break;
            }
        }
        if (firstBlank == true && lastBlank == false) {
            utils::debugPrint("Xenium 8MB chip order image, swapping quarters\n");
            for (uint32_t i = 0; i < flashData->size / 2; i++) {
                uint32_t other = i ^ 0x600000;
                char value = flashData->data[i];
                flashData->data[i] = flashData->data[other];
                flashData->data[other] = value;
            }
        }
    }

    uint8_t banks = context::getModchip()->getFlashBankCount(mRecovery);
    for (uint8_t i = 0; i < banks; i++) {
        EnterCriticalSection(&data->mutex);
        data->currentStep = i + 1;
        LeaveCriticalSection(&data->mutex);

        uint8_t bank = context::getModchip()->getFlashBank(mRecovery, i);
        uint32_t bankSize = context::getModchip()->getBankSize(bank);
        uint32_t memOffset = context::getModchip()->getBankMemOffset(bank);

        if (context::getModchip()->getFlashBankType(mRecovery, i) == bankTypeSystem || mUpdate == false) {

            bool isUpdate = mRecovery ? false : mUpdate;

            if (memOffset < flashData->size) {
                utils::dataContainer* bankData = new utils::dataContainer(flashData->data, bankSize, bankSize);
                memcpy(bankData->data, flashData->data + (memOffset % flashData->size), bankSize);

                bool verified = false;
                for (int attempt = 0; attempt < 3 && !verified; attempt++) {
                    if (attempt == 0) {
                        context::getModchip()->markUnchangedSectors(bank, bankData, isUpdate);
                    }

                    setResponse(data, flashUpdateErasing);
                    context::getModchip()->eraseBank(bank, isUpdate);

                    setResponse(data, flashUpdateWriting);
                    context::getModchip()->writeBank(bank, bankData, isUpdate);
                    modchip::clearUnchangedSectors();

                    setResponse(data, flashUpdateVerifying);
                    verified = context::getModchip()->verifyBank(bank, bankData, isUpdate);
                }
                delete (bankData);

                if (!verified) {
                    setResponse(data, flashUpdateVerificationFailed);
                    delete (flashData);
                    return 0;
                }
            } else {
                setResponse(data, flashUpdateErasing);
                context::getModchip()->eraseBank(bank, isUpdate);
            }
        }

        if (mRecovery == true) {
            context::getModchip()->disableRecovery();
        }
    }

    setResponse(data, flashUpdateDone);
    delete (flashData);

    return 0;
}

void flashUpdate::setResponse(flashUpdateData* data, flashUpdateResponse response) {
    EnterCriticalSection(&data->mutex);
    data->response = response;
    LeaveCriticalSection(&data->mutex);
}
