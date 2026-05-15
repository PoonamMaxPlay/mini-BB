#include "CleanCamAudioRecorder.h"

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCamAudio"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#define LOGD(...)
#define LOGE(...)
#endif

namespace CleanCam {

AudioRecorder::AudioRecorder() : mStream(nullptr), mIsRecording(false), mSampleRate(44100), mChannels(1) {}

AudioRecorder::~AudioRecorder() { stop(); }

aaudio_data_callback_result_t AudioRecorder::dataCallback(
    AAudioStream* stream, void* userData, void* audioData, int32_t numFrames) {
    auto* self = static_cast<AudioRecorder*>(userData);
    if (!self->mIsRecording) return AAUDIO_CALLBACK_RESULT_STOP;

    auto* data = static_cast<int16_t*>(audioData);
    int totalSamples = numFrames * self->mChannels;
    self->mPcmBuffer.insert(self->mPcmBuffer.end(), data, data + totalSamples);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

bool AudioRecorder::start(int sampleRate, int channels) {
    if (mIsRecording) return true;
    mSampleRate = sampleRate;
    mChannels = channels;
    mPcmBuffer.clear();

    AAudioStreamBuilder* builder = nullptr;
    aaudio_result_t result = AAudio_createStreamBuilder(&builder);
    if (result != AAUDIO_OK) { LOGE("createStreamBuilder failed: %d", result); return false; }

    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_INPUT);
    AAudioStreamBuilder_setSampleRate(builder, sampleRate);
    AAudioStreamBuilder_setChannelCount(builder, channels);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setDataCallback(builder, dataCallback, this);

    result = AAudioStreamBuilder_openStream(builder, &mStream);
    AAudioStreamBuilder_delete(builder);

    if (result != AAUDIO_OK) { LOGE("openStream failed: %d", result); return false; }

    mIsRecording = true;
    result = AAudioStream_requestStart(mStream);
    if (result != AAUDIO_OK) {
        LOGE("requestStart failed: %d", result);
        mIsRecording = false;
        AAudioStream_close(mStream);
        mStream = nullptr;
        return false;
    }

    LOGD("Audio recording started: %dHz, %dch", sampleRate, channels);
    return true;
}

void AudioRecorder::stop() {
    mIsRecording = false;
    if (mStream) {
        AAudioStream_requestStop(mStream);
        AAudioStream_close(mStream);
        mStream = nullptr;
        LOGD("Audio recording stopped. %zu samples captured", mPcmBuffer.size());
    }
}

} // namespace CleanCam
