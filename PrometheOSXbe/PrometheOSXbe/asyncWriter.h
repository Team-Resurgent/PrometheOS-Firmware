#pragma once

#include "fileSystem.h"
#include "xboxinternals.h"
#include <xtl.h>

// Writes to an open file on a helper thread, so the caller can receive while the disk is busy
class AsyncWriter {
  public:
    AsyncWriter() : mThread(NULL), mJob(NULL), mIdle(NULL), mHandle(0), mBuffer(NULL), mLength(0), mQuit(false), mFailed(false) {
    }

    ~AsyncWriter() {
        finish();
    }

    bool start(uint32_t fileHandle) {
        mHandle = fileHandle;
        mJob = CreateEvent(NULL, FALSE, FALSE, NULL);
        mIdle = CreateEvent(NULL, TRUE, TRUE, NULL);
        if (mJob != NULL && mIdle != NULL) {
            mThread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)run, this, 0, NULL);
        }
        if (mThread == NULL) {
            release();
        }
        return mThread != NULL;
    }

    // Waits for the previous write, then queues this one. The buffer must stay untouched until the next call returns.
    bool submit(char* buffer, uint32_t length) {
        WaitForSingleObject(mIdle, INFINITE);
        if (mFailed) {
            return false;
        }
        mBuffer = buffer;
        mLength = length;
        ResetEvent(mIdle);
        SetEvent(mJob);
        return true;
    }

    // Waits for the last write and stops the thread. False if any write failed.
    bool finish() {
        if (mThread != NULL) {
            WaitForSingleObject(mIdle, INFINITE);
            mQuit = true;
            SetEvent(mJob);
            WaitForSingleObject(mThread, INFINITE);
        }
        release();
        return !mFailed;
    }

  private:
    static DWORD WINAPI run(LPVOID param) {
        AsyncWriter* self = (AsyncWriter*)param;
        for (;;) {
            WaitForSingleObject(self->mJob, INFINITE);
            if (self->mQuit) {
                return 0;
            }
            uint32_t written = 0;
            if (!fileSystem::fileWrite(self->mHandle, self->mBuffer, self->mLength, written) || written != self->mLength) {
                self->mFailed = true;
            }
            SetEvent(self->mIdle);
        }
    }

    void release() {
        if (mThread != NULL) {
            CloseHandle(mThread);
            mThread = NULL;
        }
        if (mJob != NULL) {
            CloseHandle(mJob);
            mJob = NULL;
        }
        if (mIdle != NULL) {
            CloseHandle(mIdle);
            mIdle = NULL;
        }
    }

    HANDLE mThread;
    HANDLE mJob;
    HANDLE mIdle;
    uint32_t mHandle;
    char* mBuffer;
    uint32_t mLength;
    volatile bool mQuit;
    volatile bool mFailed;
};
