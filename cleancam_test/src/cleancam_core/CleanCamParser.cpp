#include "CleanCamParser.h"
#include <algorithm>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCamParser"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#include <cstdio>
#define LOGD(...) printf(__VA_ARGS__)
#define LOGE(...) fprintf(stderr, __VA_ARGS__)
#endif

namespace CleanCam {

Parser::Parser() : mWidth(0), mHeight(0), mTimeScale(30000),
                   mAudioSampleRate(0), mAudioChannels(0), mAudioTimeScale(0),
                   mCurrentTrackIsAudio(false) {}

Parser::~Parser() { if (mFile.is_open()) mFile.close(); }

uint64_t Parser::getDurationMs() const {
    if (mTimeScale == 0) return 0;
    uint64_t ticks = 0;
    for (const auto& s : mVideoSamples) ticks += s.duration;
    return (ticks * 1000) / mTimeScale;
}

bool Parser::parse(const std::string& filepath) {
    mFile.open(filepath, std::ios::binary);
    if (!mFile.is_open()) { LOGE("Cannot open: %s", filepath.c_str()); return false; }

    mVideoSamples.clear();
    mAudioSamples.clear();
    mSps.clear(); mPps.clear(); mAacConfig.clear();

    mFile.seekg(0, std::ios::end);
    uint64_t fileSize = mFile.tellg();
    mFile.seekg(0, std::ios::beg);

    parseBox(fileSize);

    LOGD("Parse done: %zu video, %zu audio samples, %ux%u, %llu ms",
         mVideoSamples.size(), mAudioSamples.size(), mWidth, mHeight, getDurationMs());
    return !mVideoSamples.empty();
}

void Parser::parseBox(uint64_t endPos) {
    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();
        if (size == 0 || size < 8) break;
        uint64_t boxEnd = startPos + size;

        if (type == "moov") { parseBox(boxEnd); }
        else if (type == "trak") { parseTrak(boxEnd); }
        else { mFile.seekg(boxEnd, std::ios::beg); }
    }
}

void Parser::parseTrak(uint64_t endPos) {
    mCurrentTrackIsAudio = false;
    mTempSizes.clear(); mTempOffsets.clear(); mTempDurations.clear(); mTempKeyframes.clear();

    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();
        if (size == 0 || size < 8) break;
        uint64_t boxEnd = startPos + size;

        if (type == "tkhd") { parseTkhd(boxEnd); }
        else if (type == "mdia") { parseMdia(boxEnd); }
        else { mFile.seekg(boxEnd, std::ios::beg); }
    }
    flushCurrentTrack();
}

void Parser::parseTkhd(uint64_t endPos) {
    uint32_t versionFlags = readU32();
    uint8_t version = (versionFlags >> 24) & 0xFF;
    if (version == 0) {
        readU32(); readU32(); // creation, modification
        readU32(); // track_id
        readU32(); // reserved
        readU32(); // duration
    } else {
        readU64(); readU64(); readU32(); readU32(); readU64();
    }
    // Skip to width/height at end of tkhd
    mFile.seekg(endPos - 8, std::ios::beg);
    uint32_t wFixed = readU32();
    uint32_t hFixed = readU32();
    uint32_t w = wFixed >> 16;
    uint32_t h = hFixed >> 16;
    if (w > 0 && h > 0 && !mCurrentTrackIsAudio) {
        mWidth = w; mHeight = h;
    }
}

void Parser::parseHdlr(uint64_t endPos) {
    readU32(); readU32(); // version, pre_defined
    std::string handlerType = readFourCC();
    mCurrentTrackIsAudio = (handlerType == "soun");
    LOGD("Handler: %s (%s)", handlerType.c_str(), mCurrentTrackIsAudio ? "audio" : "video");
    mFile.seekg(endPos, std::ios::beg);
}

void Parser::parseMdia(uint64_t endPos) {
    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();
        if (size == 0 || size < 8) break;
        uint64_t boxEnd = startPos + size;

        if (type == "mdhd") {
            uint32_t vf = readU32();
            uint8_t ver = (vf >> 24);
            if (ver == 0) { readU32(); readU32(); } else { readU64(); readU64(); }
            uint32_t ts = readU32();
            if (!mCurrentTrackIsAudio) mTimeScale = ts;
            else mAudioTimeScale = ts;
            mFile.seekg(boxEnd, std::ios::beg);
        } else if (type == "hdlr") { parseHdlr(boxEnd); }
        else if (type == "minf") { parseMinf(boxEnd); }
        else { mFile.seekg(boxEnd, std::ios::beg); }
    }
}

void Parser::parseMinf(uint64_t endPos) {
    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();
        if (size == 0 || size < 8) break;
        uint64_t boxEnd = startPos + size;

        if (type == "stbl") { parseStbl(boxEnd); }
        else { mFile.seekg(boxEnd, std::ios::beg); }
    }
}

void Parser::parseStbl(uint64_t endPos) {
    while (static_cast<uint64_t>(mFile.tellg()) < endPos) {
        uint64_t startPos = mFile.tellg();
        uint32_t size = readU32();
        std::string type = readFourCC();
        if (size == 0 || size < 8) break;
        uint64_t boxEnd = startPos + size;

        if (type == "stsz") {
            readU32(); uint32_t defSize = readU32(); uint32_t count = readU32();
            for (uint32_t i = 0; i < count; ++i)
                mTempSizes.push_back(defSize == 0 ? readU32() : defSize);
        } else if (type == "stco") {
            readU32(); uint32_t count = readU32();
            for (uint32_t i = 0; i < count; ++i) mTempOffsets.push_back(readU32());
        } else if (type == "co64") {
            readU32(); uint32_t count = readU32();
            for (uint32_t i = 0; i < count; ++i) mTempOffsets.push_back(readU64());
        } else if (type == "stts") {
            readU32(); uint32_t count = readU32();
            for (uint32_t i = 0; i < count; ++i) {
                uint32_t sc = readU32(); uint32_t delta = readU32();
                for (uint32_t j = 0; j < sc; ++j) mTempDurations.push_back(delta);
            }
        } else if (type == "stss") {
            readU32(); uint32_t count = readU32();
            for (uint32_t i = 0; i < count; ++i) mTempKeyframes.push_back(readU32());
        } else if (type == "stsd") {
            readU32(); uint32_t entryCount = readU32();
            // Check for avcC or esds inside
            uint64_t stsdEnd = boxEnd;
            // Parse sub-boxes within stsd entries
            for (uint32_t e = 0; e < entryCount && (uint64_t)mFile.tellg() < stsdEnd; ++e) {
                uint64_t eStart = mFile.tellg();
                uint32_t eSize = readU32();
                std::string eType = readFourCC();
                uint64_t eEnd = eStart + eSize;
                if (eType == "avc1" || eType == "avc3") {
                    // Skip fixed fields (78 bytes after size+type)
                    mFile.seekg(eStart + 8 + 70, std::ios::beg);
                    // Parse sub-boxes (avcC)
                    while ((uint64_t)mFile.tellg() < eEnd) {
                        uint64_t ss = mFile.tellg();
                        uint32_t ssz = readU32();
                        std::string st = readFourCC();
                        if (st == "avcC") { parseAvcC(ss + ssz); }
                        else { mFile.seekg(ss + ssz, std::ios::beg); }
                    }
                } else if (eType == "mp4a") {
                    mFile.seekg(eStart + 8 + 20, std::ios::beg);
                    mAudioChannels = readU16();
                    readU16(); readU16(); readU16(); // sampleSize, compression, packetSize
                    uint32_t srFixed = readU32();
                    mAudioSampleRate = srFixed >> 16;
                    // Parse sub-boxes (esds)
                    while ((uint64_t)mFile.tellg() < eEnd) {
                        uint64_t ss = mFile.tellg();
                        uint32_t ssz = readU32();
                        std::string st = readFourCC();
                        if (st == "esds") { parseEsds(ss + ssz); }
                        else { mFile.seekg(ss + ssz, std::ios::beg); }
                    }
                }
                mFile.seekg(eEnd, std::ios::beg);
            }
        }
        mFile.seekg(boxEnd, std::ios::beg);
    }
}

void Parser::parseAvcC(uint64_t endPos) {
    uint8_t configVersion; mFile.read((char*)&configVersion, 1);
    mFile.seekg(2, std::ios::cur); // profile, compat
    uint8_t lengthSize; mFile.read((char*)&lengthSize, 1);

    uint8_t numSps; mFile.read((char*)&numSps, 1);
    numSps &= 0x1F;
    for (int i = 0; i < numSps; ++i) {
        uint16_t spsLen = readU16();
        mSps.resize(spsLen);
        mFile.read(reinterpret_cast<char*>(mSps.data()), spsLen);
    }
    uint8_t numPps; mFile.read((char*)&numPps, 1);
    for (int i = 0; i < numPps; ++i) {
        uint16_t ppsLen = readU16();
        mPps.resize(ppsLen);
        mFile.read(reinterpret_cast<char*>(mPps.data()), ppsLen);
    }
    mFile.seekg(endPos, std::ios::beg);
}

void Parser::parseEsds(uint64_t endPos) {
    readU32(); // version
    // Skip ES_Descriptor header to find DecoderSpecificInfo
    // Simple approach: scan for tag 0x05
    while ((uint64_t)mFile.tellg() < endPos) {
        uint8_t tag; mFile.read((char*)&tag, 1);
        if (tag == 0x05) {
            uint8_t len; mFile.read((char*)&len, 1);
            mAacConfig.resize(len);
            mFile.read(reinterpret_cast<char*>(mAacConfig.data()), len);
            break;
        }
    }
    mFile.seekg(endPos, std::ios::beg);
}

void Parser::flushCurrentTrack() {
    size_t count = mTempSizes.size();

    if (mCurrentTrackIsAudio) {
        for (size_t i = 0; i < count; ++i) {
            AudioSampleInfo info;
            info.size = mTempSizes[i];
            info.offset = (i < mTempOffsets.size()) ? mTempOffsets[i] : 0;
            info.duration = (i < mTempDurations.size()) ? mTempDurations[i] : 0;
            mAudioSamples.push_back(info);
        }
    } else {
        for (size_t i = 0; i < count; ++i) {
            SampleInfo info;
            info.size = mTempSizes[i];
            info.offset = (i < mTempOffsets.size()) ? mTempOffsets[i] : 0;
            info.duration = (i < mTempDurations.size()) ? mTempDurations[i] : 0;
            info.isKeyframe = false;
            if (!mTempKeyframes.empty()) {
                info.isKeyframe = std::find(mTempKeyframes.begin(), mTempKeyframes.end(), i+1) != mTempKeyframes.end();
            }
            mVideoSamples.push_back(info);
        }
    }
}

uint32_t Parser::readU32() {
    uint8_t b[4]; mFile.read((char*)b, 4);
    return (b[0]<<24)|(b[1]<<16)|(b[2]<<8)|b[3];
}

uint16_t Parser::readU16() {
    uint8_t b[2]; mFile.read((char*)b, 2);
    return (b[0]<<8)|b[1];
}

uint64_t Parser::readU64() {
    uint8_t b[8]; mFile.read((char*)b, 8);
    uint64_t v = 0; for (int i = 0; i < 8; ++i) v = (v<<8)|b[i];
    return v;
}

std::string Parser::readFourCC() {
    char b[5] = {0}; mFile.read(b, 4); return std::string(b);
}

} // namespace CleanCam
