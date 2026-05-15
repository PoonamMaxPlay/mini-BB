#ifndef CLEAN_CAM_MUXER_H
#define CLEAN_CAM_MUXER_H

#include <vector>
#include <string>
#include <fstream>
#include <cstdint>

namespace CleanCam {

struct SampleInfo {
    uint32_t size;
    uint64_t offset;
    uint32_t duration;
    bool isKeyframe;
};

struct AudioSampleInfo {
    uint32_t size;
    uint64_t offset;
    uint32_t duration;
};

class Muxer {
public:
    Muxer();
    ~Muxer();

    bool open(const std::string& filepath);

    // Video samples
    void addVideoSample(const uint8_t* data, uint32_t size, uint32_t duration, bool isKeyframe);

    // Audio samples (Phase 5)
    void addAudioSample(const uint8_t* data, uint32_t size, uint32_t duration);

    void close();

    // Configuration
    void setDimensions(uint32_t width, uint32_t height) { mWidth = width; mHeight = height; }
    void setTimeScale(uint32_t ts) { mTimeScale = ts; }
    void setAudioConfig(uint32_t sampleRate, uint32_t channels, const uint8_t* aacConfig, uint32_t configSize);

    uint32_t getWidth() const { return mWidth; }
    uint32_t getHeight() const { return mHeight; }

private:
    std::ofstream mFile;
    std::vector<SampleInfo> mVideoSamples;
    std::vector<AudioSampleInfo> mAudioSamples;
    uint64_t mCurrentOffset;
    uint32_t mWidth;
    uint32_t mHeight;
    uint32_t mTimeScale;

    // Audio config
    bool mHasAudio;
    uint32_t mAudioSampleRate;
    uint32_t mAudioChannels;
    std::vector<uint8_t> mAacConfig;

    void writeU32(uint32_t value);
    void writeU16(uint16_t value);
    void writeU64(uint64_t value);
    void writeFourCC(const char* fcc);

    void writeFtyp();
    void writeMoov();
    void writeMvhd();
    void writeVideoTrak();
    void writeAudioTrak();
    void writeMdia(bool isAudio);
    void writeMinf(bool isAudio);
    void writeVideoStbl();
    void writeAudioStbl();
};

} // namespace CleanCam

#endif // CLEAN_CAM_MUXER_H
