#include "CleanCamAudioEncoder.h"

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCamAudioEnc"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#define LOGD(...)
#define LOGE(...)
#endif

namespace CleanCam {

AudioEncoder::AudioEncoder() : mCodec(nullptr), mSampleRate(44100), mChannels(1), mBitrate(128000), mStarted(false) {}

AudioEncoder::~AudioEncoder() { stop(); }

bool AudioEncoder::configure(int sampleRate, int channels, int bitrate) {
    mSampleRate = sampleRate;
    mChannels = channels;
    mBitrate = bitrate;

    mCodec = AMediaCodec_createEncoderByType("audio/mp4a-latm");
    if (!mCodec) { LOGE("Failed to create AAC encoder"); return false; }

    AMediaFormat* format = AMediaFormat_new();
    AMediaFormat_setString(format, AMEDIAFORMAT_KEY_MIME, "audio/mp4a-latm");
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_SAMPLE_RATE, sampleRate);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_CHANNEL_COUNT, channels);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_BIT_RATE, bitrate);
    AMediaFormat_setInt32(format, AMEDIAFORMAT_KEY_AAC_PROFILE, 2); // AAC-LC

    media_status_t status = AMediaCodec_configure(mCodec, format, nullptr, nullptr, AMEDIACODEC_CONFIGURE_FLAG_ENCODE);
    AMediaFormat_delete(format);

    if (status != AMEDIA_OK) { LOGE("AAC configure failed: %d", status); return false; }

    status = AMediaCodec_start(mCodec);
    if (status != AMEDIA_OK) { LOGE("AAC start failed: %d", status); return false; }

    mStarted = true;
    LOGD("AAC encoder configured: %dHz, %dch, %dbps", sampleRate, channels, bitrate);
    return true;
}

bool AudioEncoder::encode(const int16_t* pcmData, uint32_t sampleCount,
                           std::vector<std::vector<uint8_t>>& outFrames,
                           std::vector<uint32_t>& outDurations) {
    if (!mCodec || !mStarted) return false;

    uint32_t bytesTotal = sampleCount * sizeof(int16_t);
    uint32_t offset = 0;

    while (offset < bytesTotal) {
        // Feed input
        ssize_t inputIdx = AMediaCodec_dequeueInputBuffer(mCodec, 10000);
        if (inputIdx >= 0) {
            size_t bufSize;
            uint8_t* buf = AMediaCodec_getInputBuffer(mCodec, inputIdx, &bufSize);
            uint32_t toWrite = std::min((uint32_t)bufSize, bytesTotal - offset);
            memcpy(buf, reinterpret_cast<const uint8_t*>(pcmData) + offset, toWrite);
            uint64_t pts = (uint64_t)(offset / sizeof(int16_t) / mChannels) * 1000000 / mSampleRate;
            AMediaCodec_queueInputBuffer(mCodec, inputIdx, 0, toWrite, pts, 0);
            offset += toWrite;
        }

        // Drain output
        AMediaCodecBufferInfo info;
        ssize_t outputIdx = AMediaCodec_dequeueOutputBuffer(mCodec, &info, 10000);
        if (outputIdx >= 0) {
            size_t outSize;
            uint8_t* outBuf = AMediaCodec_getOutputBuffer(mCodec, outputIdx, &outSize);
            if (info.flags & 2) { // BUFFER_FLAG_CODEC_CONFIG
                mCodecConfig.assign(outBuf, outBuf + info.size);
            } else if (info.size > 0) {
                outFrames.push_back(std::vector<uint8_t>(outBuf, outBuf + info.size));
                // Duration in audio timescale ticks (1024 samples per AAC frame)
                outDurations.push_back(1024);
            }
            AMediaCodec_releaseOutputBuffer(mCodec, outputIdx, false);
        }
    }

    return true;
}

bool AudioEncoder::flush(std::vector<std::vector<uint8_t>>& outFrames,
                          std::vector<uint32_t>& outDurations) {
    if (!mCodec || !mStarted) return false;

    // Signal EOS
    ssize_t inputIdx = AMediaCodec_dequeueInputBuffer(mCodec, 10000);
    if (inputIdx >= 0) {
        AMediaCodec_queueInputBuffer(mCodec, inputIdx, 0, 0, 0, AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM);
    }

    // Drain remaining
    for (int i = 0; i < 100; ++i) {
        AMediaCodecBufferInfo info;
        ssize_t outputIdx = AMediaCodec_dequeueOutputBuffer(mCodec, &info, 10000);
        if (outputIdx >= 0) {
            if (info.flags & AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM) {
                AMediaCodec_releaseOutputBuffer(mCodec, outputIdx, false);
                break;
            }
            size_t outSize;
            uint8_t* outBuf = AMediaCodec_getOutputBuffer(mCodec, outputIdx, &outSize);
            if (info.size > 0 && !(info.flags & 2)) {
                outFrames.push_back(std::vector<uint8_t>(outBuf, outBuf + info.size));
                outDurations.push_back(1024);
            }
            AMediaCodec_releaseOutputBuffer(mCodec, outputIdx, false);
        }
    }
    return true;
}

void AudioEncoder::stop() {
    if (mCodec) {
        if (mStarted) AMediaCodec_stop(mCodec);
        AMediaCodec_delete(mCodec);
        mCodec = nullptr;
        mStarted = false;
    }
}

} // namespace CleanCam
