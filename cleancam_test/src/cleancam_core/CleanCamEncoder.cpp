#include "CleanCamEncoder.h"
#include <android/log.h>

#define LOG_TAG "CleanCamEncoder"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

namespace CleanCam {

Encoder::Encoder() : mCodec(nullptr), mInputSurface(nullptr), mIsRunning(false), mWidth(0), mHeight(0), mFps(30) {}

Encoder::~Encoder() {
    stop();
}

bool Encoder::configure(int width, int height, int bitrate, int fps) {
    mWidth = width;
    mHeight = height;
    mFps = fps;

    mCodec = AMediaCodec_createEncoderByType("video/avc");
    if (!mCodec) {
        LOGE("Failed to create encoder for video/avc");
        return false;
    }

    AMediaFormat* format = AMediaFormat_new();
    AMediaFormat_setString(format, AMEDIAFORMAT_KEY_MIME, "video/avc");
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_WIDTH, width);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_HEIGHT, height);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_BIT_RATE, bitrate);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_FRAME_RATE, fps);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_I_FRAME_INTERVAL, 1);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_COLOR_FORMAT, 0x7f000789); // COLOR_FormatSurface

    media_status_t status = AMediaCodec_configure(mCodec, format, nullptr, nullptr, AMEDIACODEC_CONFIGURE_FLAG_ENCODE);
    AMediaFormat_delete(format);

    if (status != AMEDIA_OK) {
        LOGE("Codec configuration failed: %d", status);
        return false;
    }

    status = AMediaCodec_createInputSurface(mCodec, &mInputSurface);
    if (status != AMEDIA_OK) {
        LOGE("Failed to create input surface: %d", status);
        return false;
    }

    return true;
}

bool Encoder::start(EncodedFrameCallback callback) {
    if (!mCodec) return false;
    mCallback = callback;
    mIsRunning = true;
    
    media_status_t status = AMediaCodec_start(mCodec);
    if (status != AMEDIA_OK) {
        LOGE("Failed to start codec: %d", status);
        return false;
    }

    mThread = std::thread(&Encoder::encodingLoop, this);
    return true;
}

void Encoder::stop() {
    mIsRunning = false;
    if (mThread.joinable()) {
        mThread.join();
    }
    if (mCodec) {
        AMediaCodec_stop(mCodec);
        AMediaCodec_delete(mCodec);
        mCodec = nullptr;
    }
    if (mInputSurface) {
        ANativeWindow_release(mInputSurface);
        mInputSurface = nullptr;
    }
}

void Encoder::encodingLoop() {
    AMediaCodecBufferInfo info;
    while (mIsRunning) {
        ssize_t index = AMediaCodec_dequeueOutputBuffer(mCodec, &info, 10000); // 10ms timeout
        if (index >= 0) {
            size_t size;
            uint8_t* buffer = AMediaCodec_getOutputBuffer(mCodec, index, &size);
            
            if (buffer && mCallback) {
                bool isKeyframe = (info.flags & AMEDIACODEC_BUFFER_FLAG_KEY_FRAME);
                // Simple pts calculation if not provided correctly by camera surface
                uint32_t durationPerFrame = 1000 / mFps; 
                mCallback(buffer, info.size, durationPerFrame, isKeyframe);
            }

            AMediaCodec_releaseOutputBuffer(mCodec, index, false);
        } else if (index == AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED) {
            LOGD("Encoder output format changed");
        } else if (index == AMEDIACODEC_INFO_TRY_AGAIN_LATER) {
            // No buffer available yet
        }
    }
}

} // namespace CleanCam
