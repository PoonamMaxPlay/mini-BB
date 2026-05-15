#include "CleanCamMuxer.h"
#include <iostream>
#include <stack>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCam"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#else
#define LOGE(...) std::cerr << __VA_ARGS__ << std::endl
#define LOGD(...) std::cout << __VA_ARGS__ << std::endl
#endif

namespace CleanCam {

Muxer::Muxer() : mCurrentOffset(0), mWidth(1920), mHeight(1080), mTimeScale(30000) {}

Muxer::~Muxer() {
    if (mFile.is_open()) {
        close();
    }
}

// Helper to handle nested box sizes automatically
struct BoxGuard {
    std::ofstream& file;
    uint64_t start;
    BoxGuard(std::ofstream& f, const char* type) : file(f) {
        start = file.tellp();
        uint8_t placeholder[8] = {0, 0, 0, 0, (uint8_t)type[0], (uint8_t)type[1], (uint8_t)type[2], (uint8_t)type[3]};
        file.write((char*)placeholder, 8);
    }
    ~BoxGuard() {
        uint64_t end = file.tellp();
        uint32_t size = static_cast<uint32_t>(end - start);
        file.seekp(start);
        uint8_t sizeBuf[4];
        sizeBuf[0] = (size >> 24) & 0xFF;
        sizeBuf[1] = (size >> 16) & 0xFF;
        sizeBuf[2] = (size >> 8) & 0xFF;
        sizeBuf[3] = size & 0xFF;
        file.write((char*)sizeBuf, 4);
        file.seekp(end);
    }
};

bool Muxer::open(const std::string& filepath) {
    mFile.open(filepath, std::ios::binary);
    if (!mFile.is_open()) return false;

    writeFtyp();

    // Start MDAT
    writeU32(0); // Placeholder
    writeFourCC("mdat");
    mCurrentOffset = mFile.tellp();

    return true;
}

void Muxer::addVideoSample(const uint8_t* data, uint32_t size, uint32_t duration, bool isKeyframe) {
    SampleInfo info;
    info.size = size;
    info.offset = mCurrentOffset;
    info.duration = duration;
    info.isKeyframe = isKeyframe;
    mVideoSamples.push_back(info);
    mFile.write(reinterpret_cast<const char*>(data), size);
    mCurrentOffset += size;
}

void Muxer::close() {
    if (!mFile.is_open()) return;
    uint64_t endOfMdat = mFile.tellp();
    mFile.seekp(28); // Skip ftyp
    writeU32(static_cast<uint32_t>(endOfMdat - 28));
    mFile.seekp(endOfMdat);
    writeMoov();
    mFile.close();
}

void Muxer::writeU32(uint32_t value) {
    uint8_t b[4] = {(uint8_t)(value >> 24), (uint8_t)(value >> 16), (uint8_t)(value >> 8), (uint8_t)value};
    mFile.write((char*)b, 4);
}

void Muxer::writeFourCC(const char* fcc) { mFile.write(fcc, 4); }

void Muxer::writeFtyp() {
    writeU32(28);
    writeFourCC("ftyp");
    writeFourCC("mp42");
    writeU32(0);
    writeFourCC("mp42");
    writeFourCC("isom");
    writeFourCC("avc1");
}

void Muxer::writeMoov() {
    BoxGuard g(mFile, "moov");
    writeMvhd();
    writeTrak();
}

void Muxer::writeMvhd() {
    BoxGuard g(mFile, "mvhd");
    writeU32(0); // version & flags
    writeU32(0); // creation
    writeU32(0); // mod
    writeU32(mTimeScale);
    uint32_t dur = 0; for (const auto& s : mVideoSamples) dur += s.duration;
    writeU32(dur);
    writeU32(0x00010000); // rate
    writeU32(0x01000000); // volume
    writeU32(0); writeU32(0); // reserved
    writeU32(0x00010000); writeU32(0); writeU32(0);
    writeU32(0); writeU32(0x00010000); writeU32(0);
    writeU32(0); writeU32(0); writeU32(0x40000000);
    for (int i = 0; i < 6; ++i) writeU32(0);
    writeU32(2); // next track id
}

void Muxer::writeTrak() {
    BoxGuard g(mFile, "trak");
    {
        BoxGuard g2(mFile, "tkhd");
        writeU32(0x00000003);
        writeU32(0); writeU32(0);
        writeU32(1); // id
        writeU32(0); // res
        uint32_t dur = 0; for (const auto& s : mVideoSamples) dur += s.duration;
        writeU32(dur);
        writeU32(0); writeU32(0);
        writeU32(0); writeU32(0);
        writeU32(0); writeU32(0);
        writeU32(0x00010000); writeU32(0); writeU32(0);
        writeU32(0); writeU32(0x00010000); writeU32(0);
        writeU32(0); writeU32(0); writeU32(0x40000000);
        writeU32(mWidth << 16);
        writeU32(mHeight << 16);
    }
    writeMdia();
}

void Muxer::writeMdia() {
    BoxGuard g(mFile, "mdia");
    {
        BoxGuard g2(mFile, "mdhd");
        writeU32(0); writeU32(0); writeU32(0);
        writeU32(mTimeScale);
        uint32_t dur = 0; for (const auto& s : mVideoSamples) dur += s.duration;
        writeU32(dur);
        writeU32(0x55C40000);
    }
    {
        BoxGuard g2(mFile, "hdlr");
        writeU32(0); writeU32(0);
        writeFourCC("vide");
        writeU32(0); writeU32(0); writeU32(0);
        mFile.write("VideoHandler", 13);
    }
    writeMinf();
}

void Muxer::writeMinf() {
    BoxGuard g(mFile, "minf");
    { BoxGuard g2(mFile, "vmhd"); writeU32(1); writeU32(0); writeU32(0); }
    {
        BoxGuard g2(mFile, "dinf");
        BoxGuard g3(mFile, "dref");
        writeU32(0); writeU32(1);
        BoxGuard g4(mFile, "url ");
        writeU32(1);
    }
    writeStbl();
}

void Muxer::writeStbl() {
    BoxGuard g(mFile, "stbl");
    {
        BoxGuard g2(mFile, "stsd");
        writeU32(0); writeU32(1);
        {
            BoxGuard g3(mFile, "avc1");
            for (int i = 0; i < 6; ++i) mFile.put(0);
            writeU32(1);
            for (int i = 0; i < 16; ++i) mFile.put(0);
            writeU32(mWidth << 16); writeU32(mHeight << 16);
            writeU32(0x00480000); writeU32(0x00480000);
            writeU32(0); writeU32(1);
            mFile.put(0); for (int i = 0; i < 31; ++i) mFile.put(0);
            writeU32(0x0018FFFF);
        }
    }
    {
        BoxGuard g2(mFile, "stts");
        writeU32(0); writeU32(mVideoSamples.empty() ? 0 : 1);
        if (!mVideoSamples.empty()) {
            writeU32(static_cast<uint32_t>(mVideoSamples.size()));
            writeU32(mVideoSamples[0].duration);
        }
    }
    {
        BoxGuard g2(mFile, "stsc");
        writeU32(0); writeU32(1);
        writeU32(1); writeU32(static_cast<uint32_t>(mVideoSamples.size())); writeU32(1);
    }
    {
        BoxGuard g2(mFile, "stsz");
        writeU32(0); writeU32(0);
        writeU32(static_cast<uint32_t>(mVideoSamples.size()));
        for (const auto& s : mVideoSamples) writeU32(s.size);
    }
    {
        BoxGuard g2(mFile, "stco");
        writeU32(0); writeU32(1);
        writeU32(static_cast<uint32_t>(mVideoSamples.empty() ? 0 : mVideoSamples[0].offset));
    }
}

} // namespace CleanCam
