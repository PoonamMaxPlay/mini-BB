#ifndef CLEAN_CAM_AUDIO_ENCODER_H
#define CLEAN_CAM_AUDIO_ENCODER_H

#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#include <vector>
#include <cstdint>

namespace CleanCam {

class AudioEncoder {
public:
    AudioEncoder();
    ~AudioEncoder();

    bool configure(int sampleRate = 44100, int channels = 1, int bitrate = 128000);
    
    // Encode PCM samples to AAC. Returns encoded AAC frames.
    bool encode(const int16_t* pcmData, uint32_t sampleCount,
                std::vector<std::vector<uint8_t>>& outFrames,
                std::vector<uint32_t>& outDurations);
    
    // Flush remaining frames
    bool flush(std::vector<std::vector<uint8_t>>& outFrames,
               std::vector<uint32_t>& outDurations);
    
    void stop();

    const std::vector<uint8_t>& getCodecConfig() const { return mCodecConfig; }

private:
    AMediaCodec* mCodec;
    int mSampleRate;
    int mChannels;
    int mBitrate;
    std::vector<uint8_t> mCodecConfig;
    bool mStarted;
};

} // namespace CleanCam

#endif // CLEAN_CAM_AUDIO_ENCODER_H
