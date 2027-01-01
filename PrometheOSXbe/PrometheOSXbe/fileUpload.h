#pragma once

#include "asyncWriter.h"
#include "fileSystem.h"
#include "stringUtility.h"
#include "xboxinternals.h"

// Writes the file part of a multipart upload to disk as it arrives
class fileUpload {
  public:
    fileUpload(const char* path, const char* boundary) {
        mPath = strdup(path);
        mDelimiter = stringUtility::formatString("\r\n--%s", boundary);
        mDelimiterLength = strlen(mDelimiter);
        mBuffer = (char*)malloc(headerMax + blockSize + mDelimiterLength + 4);
        mSpare = (char*)malloc(headerMax + blockSize + mDelimiterLength + 4);
        mLength = 0;
        mInData = false;
        mFailed = false;
        mDone = false;
        mOpen = mBuffer != NULL && fileSystem::fileOpen(path, fileSystem::FileModeWrite, fileSystem::FileSystem, mHandle);
        mAsync = mOpen && mSpare != NULL && mWriter.start(mHandle);
    }

    // An unfinished upload leaves no file behind
    ~fileUpload() {
        mWriter.finish();
        if (mOpen) {
            fileSystem::fileClose(mHandle);
            if (!mDone) {
                fileSystem::fileDelete(mPath);
            }
        }
        free(mPath);
        free(mDelimiter);
        free(mBuffer);
        free(mSpare);
    }

    bool isOpen() const {
        return mOpen;
    }

    void feed(const char* data, uint32_t length) {
        // Enough to hold the closing delimiter, which must not reach the file
        const uint32_t keep = mDelimiterLength + 4;
        while (length > 0 && !mFailed) {
            uint32_t take = headerMax + blockSize + keep - mLength;
            if (take > length) {
                take = length;
            }
            memcpy(mBuffer + mLength, data, take);
            mLength += take;
            data += take;
            length -= take;

            if (!mInData) {
                const int end = find("\r\n\r\n", 4);
                if (end < 0) {
                    mFailed = mLength > headerMax;
                    continue;
                }
                drop(end + 4);
                mInData = true;
            }

            // Whole blocks only, FATX is slow on writes that start mid sector
            while (mLength >= blockSize + keep && !mFailed) {
                writeBlock();
            }
        }
    }

    bool finish() {
        const int end = mInData && !mFailed ? find(mDelimiter, mDelimiterLength) : -1;
        if (end < 0 || !mWriter.finish()) {
            return false;
        }
        write(end);
        mDone = !mFailed;
        return mDone;
    }

  private:
    static const uint32_t blockSize = 256 * 1024;
    static const uint32_t headerMax = 4096;

    int find(const char* needle, uint32_t needleLength) const {
        for (uint32_t i = 0; i + needleLength <= mLength; i++) {
            if (mBuffer[i] == needle[0] && memcmp(mBuffer + i, needle, needleLength) == 0) {
                return (int)i;
            }
        }
        return -1;
    }

    void write(uint32_t length) {
        uint32_t written = 0;
        if (length > 0 && !fileSystem::fileWrite(mHandle, mBuffer, length, written)) {
            mFailed = true;
        }
    }

    // Writes one block and drops it from the buffer
    void writeBlock() {
        if (!mAsync) {
            write(blockSize);
            drop(blockSize);
            return;
        }
        if (!mWriter.submit(mBuffer, blockSize)) {
            mFailed = true;
            return;
        }
        mLength -= blockSize;
        memcpy(mSpare, mBuffer + blockSize, mLength);
        char* full = mBuffer;
        mBuffer = mSpare;
        mSpare = full;
    }

    void drop(uint32_t length) {
        mLength -= length;
        memmove(mBuffer, mBuffer + length, mLength);
    }

    char* mPath;
    char* mDelimiter;
    uint32_t mDelimiterLength;
    char* mBuffer;
    char* mSpare;
    AsyncWriter mWriter;
    bool mAsync;
    uint32_t mLength;
    uint32_t mHandle;
    bool mOpen;
    bool mInData;
    bool mFailed;
    bool mDone;
};
