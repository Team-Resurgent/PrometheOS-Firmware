#pragma once

#include "fileSystem.h"
#include "utils.h"

// Reads a file a block at a time, so a download is not limited by free RAM
class fileDownload {
  public:
    fileDownload(const char* path) {
        mRemaining = 0;
        mOpen = fileSystem::fileOpen(path, fileSystem::FileModeRead, fileSystem::FileSystem, mHandle);
        if (mOpen && !fileSystem::fileSize(mHandle, mRemaining)) {
            fileSystem::fileClose(mHandle);
            mOpen = false;
        }
    }

    ~fileDownload() {
        if (mOpen) {
            fileSystem::fileClose(mHandle);
        }
    }

    bool isOpen() const {
        return mOpen;
    }

    uint32_t remaining() const {
        return mRemaining;
    }

    // The next block of the file, NULL if the read failed
    utils::dataContainer* next() {
        const uint32_t length = mRemaining < blockSize ? mRemaining : blockSize;
        utils::dataContainer* block = new utils::dataContainer(length);
        uint32_t bytesRead = 0;
        if (block->data == NULL || !fileSystem::fileRead(mHandle, block->data, length, bytesRead) || bytesRead == 0) {
            delete (block);
            return NULL;
        }
        block->size = bytesRead;
        mRemaining -= bytesRead;
        return block;
    }

  private:
    static const uint32_t blockSize = 64 * 1024;

    uint32_t mHandle;
    uint32_t mRemaining;
    bool mOpen;
};
