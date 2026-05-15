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

class Muxer {
public:
    Muxer();
    ~Muxer();

    // Opens a file for writing
    bool open(const std::string& filepath);

    // Adds a video sample (NALU). 
    // duration is in ticks (e.g. 1/30th of a second)
    void addVideoSample(const uint8_t* data, uint32_t size, uint32_t duration, bool isKeyframe);

    // Finalizes the file and writes the MOOV atom
    void close();

private:
    std::ofstream mFile;
    std::vector<SampleInfo> mVideoSamples;
    uint64_t mCurrentOffset;
    uint32_t mWidth;
    uint32_t mHeight;
    uint32_t mTimeScale;

    // Internal atom writing helpers
    void writeU32(uint32_t value);
    void writeU64(uint64_t value);
    void writeFourCC(const char* fcc);
    
    // Atom builders
    void writeFtyp();
    void writeMoov();
    void writeMvhd();
    void writeTrak();
    void writeMdia();
    void writeMinf();
    void writeStbl();
};

} // namespace CleanCam

#endif // CLEAN_CAM_MUXER_H
