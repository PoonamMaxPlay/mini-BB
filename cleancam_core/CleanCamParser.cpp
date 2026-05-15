#include "CleanCamParser.h"
#include <iostream>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCam"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#define LOGD(...) std::cout << __VA_ARGS__ << std::endl
#define LOGE(...) std::cerr << __VA_ARGS__ << std::endl
#endif

namespace CleanCam {

Parser::Parser() {}
Parser::~Parser() { if (mFile.is_open()) mFile.close(); }

bool Parser::parse(const std::string& filepath) {
    mFile.open(filepath, std::ios::binary);
    if (!mFile.is_open()) {
        LOGE("Could not open file for parsing: %s", filepath.c_str());
        return false;
    }

    mSamples.clear();
    LOGD("Parsing file: %s", filepath.c_str());

    mFile.seekg(0, std::ios::end);
    uint64_t fileSize = mFile.tellg();
    mFile.seekg(0, std::ios::beg);

    parseBox(fileSize);

    LOGD("Parsing complete. Found %zu samples.", mSamples.size());
    return !mSamples.empty();
}

void Parser::parseBox(uint64_t endPos) {
    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();

        LOGD("Found Box: %s size: %u at %llu", type.c_str(), size, startPos);

        if (size == 0) break;

        if (type == "moov" || type == "trak" || type == "mdia" || type == "minf") {
            parseBox(startPos + size);
        } else if (type == "stbl") {
            parseStbl(startPos + size);
        } else {
            mFile.seekg(startPos + size, std::ios::beg);
        }
    }
}

void Parser::parseStbl(uint64_t endPos) {
    std::vector<uint32_t> sizes;
    std::vector<uint64_t> offsets;
    std::vector<uint32_t> durations;

    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();

        LOGD("  STBL child: %s size: %u", type.c_str(), size);

        if (type == "stsz") {
            readU32(); // version
            uint32_t defSize = readU32();
            uint32_t count = readU32();
            LOGD("    stsz count: %u defSize: %u", count, defSize);
            for (uint32_t i = 0; i < count; ++i) {
                sizes.push_back(defSize == 0 ? readU32() : defSize);
            }
        } else if (type == "stco") {
            readU32();
            uint32_t count = readU32();
            LOGD("    stco count: %u", count);
            for (uint32_t i = 0; i < count; ++i) offsets.push_back(readU32());
        } else if (type == "co64") {
            readU32();
            uint32_t count = readU32();
            LOGD("    co64 count: %u", count);
            for (uint32_t i = 0; i < count; ++i) offsets.push_back(readU64());
        } else if (type == "stts") {
            readU32();
            uint32_t count = readU32();
            LOGD("    stts count: %u", count);
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t sc = readU32();
                uint32_t delta = readU32();
                for (uint32_t j = 0; j < sc; ++j) durations.push_back(delta);
            }
        }

        mFile.seekg(startPos + size, std::ios::beg);
    }

    size_t count = sizes.size();
    if (offsets.size() < count) count = offsets.size();
    for (size_t i = 0; i < count; ++i) {
        SampleInfo info;
        info.size = sizes[i];
        info.offset = offsets[i];
        info.duration = (i < durations.size()) ? durations[i] : 0;
        info.isKeyframe = false;
        mSamples.push_back(info);
    }
}

uint32_t Parser::readU32() {
    uint8_t buffer[4];
    mFile.read(reinterpret_cast<char*>(buffer), 4);
    return (buffer[0] << 24) | (buffer[1] << 16) | (buffer[2] << 8) | buffer[3];
}

uint64_t Parser::readU64() {
    uint8_t buffer[8];
    mFile.read(reinterpret_cast<char*>(buffer), 8);
    uint64_t val = 0;
    for (int i = 0; i < 8; ++i) val = (val << 8) | buffer[i];
    return val;
}

std::string Parser::readFourCC() {
    char buffer[5] = {0};
    mFile.read(buffer, 4);
    return std::string(buffer);
}

} // namespace CleanCam
