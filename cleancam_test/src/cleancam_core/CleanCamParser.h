#ifndef CLEAN_CAM_PARSER_H
#define CLEAN_CAM_PARSER_H

#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
#include "CleanCamMuxer.h"

namespace CleanCam {

class Parser {
public:
    Parser();
    ~Parser();

    bool parse(const std::string& filepath);

    // Video samples
    const std::vector<SampleInfo>& getVideoSamples() const { return mVideoSamples; }
    // Legacy alias
    const std::vector<SampleInfo>& getSamples() const { return mVideoSamples; }

    // Audio samples
    const std::vector<AudioSampleInfo>& getAudioSamples() const { return mAudioSamples; }
    bool hasAudio() const { return !mAudioSamples.empty(); }

    // Video info
    uint32_t getWidth() const { return mWidth; }
    uint32_t getHeight() const { return mHeight; }
    uint32_t getTimeScale() const { return mTimeScale; }
    uint64_t getDurationMs() const;
    uint32_t getFrameCount() const { return static_cast<uint32_t>(mVideoSamples.size()); }

    // Audio info
    uint32_t getAudioSampleRate() const { return mAudioSampleRate; }
    uint32_t getAudioChannels() const { return mAudioChannels; }
    const std::vector<uint8_t>& getAacConfig() const { return mAacConfig; }

    // SPS/PPS for re-encoding
    const std::vector<uint8_t>& getSps() const { return mSps; }
    const std::vector<uint8_t>& getPps() const { return mPps; }

private:
    std::ifstream mFile;
    std::vector<SampleInfo> mVideoSamples;
    std::vector<AudioSampleInfo> mAudioSamples;
    
    uint32_t mWidth, mHeight, mTimeScale;
    uint32_t mAudioSampleRate, mAudioChannels, mAudioTimeScale;
    std::vector<uint8_t> mAacConfig;
    std::vector<uint8_t> mSps, mPps;

    // Current track type being parsed
    bool mCurrentTrackIsAudio;

    // Temp buffers for current track
    std::vector<uint32_t> mTempSizes;
    std::vector<uint64_t> mTempOffsets;
    std::vector<uint32_t> mTempDurations;
    std::vector<uint32_t> mTempKeyframes;

    uint32_t readU32();
    uint16_t readU16();
    uint64_t readU64();
    std::string readFourCC();

    void parseBox(uint64_t endPos);
    void parseTrak(uint64_t endPos);
    void parseMdia(uint64_t endPos);
    void parseMinf(uint64_t endPos);
    void parseStbl(uint64_t endPos);
    void parseTkhd(uint64_t endPos);
    void parseHdlr(uint64_t endPos);
    void parseAvcC(uint64_t endPos);
    void parseEsds(uint64_t endPos);
    void flushCurrentTrack();
};

} // namespace CleanCam

#endif // CLEAN_CAM_PARSER_H
