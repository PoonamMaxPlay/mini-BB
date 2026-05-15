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

    // Opens an MP4 file and parses its sample table
    bool parse(const std::string& filepath);

    // Returns the extracted samples
    const std::vector<SampleInfo>& getSamples() const { return mSamples; }

private:
    std::ifstream mFile;
    std::vector<SampleInfo> mSamples;

    // Internal parsing helpers
    uint32_t readU32();
    uint64_t readU64();
    std::string readFourCC();
    
    // Recursive box traversal
    void parseBox(uint64_t endPos);
    void parseStbl(uint64_t endPos);
};

} // namespace CleanCam

#endif // CLEAN_CAM_PARSER_H
