#ifndef CLEAN_CAM_AUDIO_RECORDER_H
#define CLEAN_CAM_AUDIO_RECORDER_H

#include <aaudio/AAudio.h>
#include <vector>
#include <atomic>
#include <cstdint>

namespace CleanCam {

class AudioRecorder {
public:
    AudioRecorder();
    ~AudioRecorder();

    bool start(int sampleRate = 44100, int channels = 1);
    void stop();

    bool isRecording() const { return mIsRecording; }
    const std::vector<int16_t>& getPcmData() const { return mPcmBuffer; }
    void clearPcmData() { mPcmBuffer.clear(); }

    int getSampleRate() const { return mSampleRate; }
    int getChannels() const { return mChannels; }

private:
    static aaudio_data_callback_result_t dataCallback(
        AAudioStream* stream, void* userData, void* audioData, int32_t numFrames);

    AAudioStream* mStream;
    std::vector<int16_t> mPcmBuffer;
    std::atomic<bool> mIsRecording;
    int mSampleRate;
    int mChannels;
};

} // namespace CleanCam

#endif // CLEAN_CAM_AUDIO_RECORDER_H
