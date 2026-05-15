#include "CleanCamMuxer.h"
#include <iostream>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCamMuxer"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#else
#define LOGE(...) fprintf(stderr, __VA_ARGS__)
#define LOGD(...) printf(__VA_ARGS__)
#endif

namespace CleanCam {

// RAII guard for auto-sizing MP4 boxes
struct BoxGuard {
    std::ofstream& file;
    uint64_t start;
    BoxGuard(std::ofstream& f, const char* type) : file(f) {
        start = file.tellp();
        uint8_t placeholder[8] = {0,0,0,0, (uint8_t)type[0], (uint8_t)type[1], (uint8_t)type[2], (uint8_t)type[3]};
        file.write((char*)placeholder, 8);
    }
    ~BoxGuard() {
        uint64_t end = file.tellp();
        uint32_t size = static_cast<uint32_t>(end - start);
        file.seekp(start);
        uint8_t buf[4] = {(uint8_t)(size>>24),(uint8_t)(size>>16),(uint8_t)(size>>8),(uint8_t)size};
        file.write((char*)buf, 4);
        file.seekp(end);
    }
};

Muxer::Muxer() : mCurrentOffset(0), mWidth(1920), mHeight(1080), mTimeScale(30000),
                 mHasAudio(false), mAudioSampleRate(44100), mAudioChannels(1) {}

Muxer::~Muxer() { if (mFile.is_open()) close(); }

void Muxer::setAudioConfig(uint32_t sampleRate, uint32_t channels, const uint8_t* aacConfig, uint32_t configSize) {
    mHasAudio = true;
    mAudioSampleRate = sampleRate;
    mAudioChannels = channels;
    if (aacConfig && configSize > 0) {
        mAacConfig.assign(aacConfig, aacConfig + configSize);
    }
}

bool Muxer::open(const std::string& filepath) {
    mFile.open(filepath, std::ios::binary);
    if (!mFile.is_open()) return false;
    writeFtyp();
    writeU32(0); // mdat size placeholder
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

void Muxer::addAudioSample(const uint8_t* data, uint32_t size, uint32_t duration) {
    AudioSampleInfo info;
    info.size = size;
    info.offset = mCurrentOffset;
    info.duration = duration;
    mAudioSamples.push_back(info);
    mFile.write(reinterpret_cast<const char*>(data), size);
    mCurrentOffset += size;
}

void Muxer::close() {
    if (!mFile.is_open()) return;
    uint64_t endOfMdat = mFile.tellp();
    // Patch mdat size (ftyp is 28 bytes)
    mFile.seekp(28);
    writeU32(static_cast<uint32_t>(endOfMdat - 28));
    mFile.seekp(endOfMdat);
    writeMoov();
    mFile.close();
    LOGD("Muxer closed. Video samples: %zu, Audio samples: %zu",
         mVideoSamples.size(), mAudioSamples.size());
}

void Muxer::writeU32(uint32_t v) {
    uint8_t b[4] = {(uint8_t)(v>>24),(uint8_t)(v>>16),(uint8_t)(v>>8),(uint8_t)v};
    mFile.write((char*)b, 4);
}

void Muxer::writeU16(uint16_t v) {
    uint8_t b[2] = {(uint8_t)(v>>8),(uint8_t)v};
    mFile.write((char*)b, 2);
}

void Muxer::writeU64(uint64_t v) {
    for (int i = 7; i >= 0; --i) { uint8_t b = (v >> (i*8)) & 0xFF; mFile.write((char*)&b, 1); }
}

void Muxer::writeFourCC(const char* fcc) { mFile.write(fcc, 4); }

void Muxer::writeFtyp() {
    writeU32(28); writeFourCC("ftyp"); writeFourCC("mp42");
    writeU32(0); writeFourCC("mp42"); writeFourCC("isom"); writeFourCC("avc1");
}

void Muxer::writeMoov() {
    BoxGuard g(mFile, "moov");
    writeMvhd();
    writeVideoTrak();
    if (mHasAudio && !mAudioSamples.empty()) writeAudioTrak();
}

void Muxer::writeMvhd() {
    BoxGuard g(mFile, "mvhd");
    writeU32(0); writeU32(0); writeU32(0);
    writeU32(mTimeScale);
    uint32_t dur = 0; for (const auto& s : mVideoSamples) dur += s.duration;
    writeU32(dur);
    writeU32(0x00010000); writeU32(0x01000000);
    writeU32(0); writeU32(0);
    writeU32(0x00010000); writeU32(0); writeU32(0);
    writeU32(0); writeU32(0x00010000); writeU32(0);
    writeU32(0); writeU32(0); writeU32(0x40000000);
    for (int i = 0; i < 6; ++i) writeU32(0);
    writeU32(mHasAudio ? 3 : 2);
}

void Muxer::writeVideoTrak() {
    BoxGuard g(mFile, "trak");
    {
        BoxGuard g2(mFile, "tkhd");
        writeU32(0x00000003); writeU32(0); writeU32(0);
        writeU32(1); writeU32(0);
        uint32_t dur = 0; for (const auto& s : mVideoSamples) dur += s.duration;
        writeU32(dur);
        writeU32(0); writeU32(0); writeU32(0); writeU32(0); writeU32(0); writeU32(0);
        writeU32(0x00010000); writeU32(0); writeU32(0);
        writeU32(0); writeU32(0x00010000); writeU32(0);
        writeU32(0); writeU32(0); writeU32(0x40000000);
        writeU32(mWidth << 16); writeU32(mHeight << 16);
    }
    writeMdia(false);
}

void Muxer::writeAudioTrak() {
    BoxGuard g(mFile, "trak");
    {
        BoxGuard g2(mFile, "tkhd");
        writeU32(0x00000003); writeU32(0); writeU32(0);
        writeU32(2); writeU32(0);
        uint32_t dur = 0; for (const auto& s : mAudioSamples) dur += s.duration;
        writeU32(dur);
        writeU32(0); writeU32(0); writeU32(0); writeU32(0); writeU32(0); writeU32(0);
        writeU32(0x00010000); writeU32(0); writeU32(0);
        writeU32(0); writeU32(0x00010000); writeU32(0);
        writeU32(0); writeU32(0); writeU32(0x40000000);
        writeU32(0); writeU32(0);
    }
    writeMdia(true);
}

void Muxer::writeMdia(bool isAudio) {
    BoxGuard g(mFile, "mdia");
    {
        BoxGuard g2(mFile, "mdhd");
        writeU32(0); writeU32(0); writeU32(0);
        writeU32(isAudio ? mAudioSampleRate : mTimeScale);
        uint32_t dur = 0;
        if (isAudio) { for (const auto& s : mAudioSamples) dur += s.duration; }
        else { for (const auto& s : mVideoSamples) dur += s.duration; }
        writeU32(dur);
        writeU32(0x55C40000);
    }
    {
        BoxGuard g2(mFile, "hdlr");
        writeU32(0); writeU32(0);
        writeFourCC(isAudio ? "soun" : "vide");
        writeU32(0); writeU32(0); writeU32(0);
        const char* name = isAudio ? "SoundHandler" : "VideoHandler";
        mFile.write(name, strlen(name) + 1);
    }
    writeMinf(isAudio);
}

void Muxer::writeMinf(bool isAudio) {
    BoxGuard g(mFile, "minf");
    if (isAudio) {
        BoxGuard g2(mFile, "smhd"); writeU32(0); writeU32(0);
    } else {
        BoxGuard g2(mFile, "vmhd"); writeU32(1); writeU32(0); writeU32(0);
    }
    {
        BoxGuard g2(mFile, "dinf");
        BoxGuard g3(mFile, "dref");
        writeU32(0); writeU32(1);
        BoxGuard g4(mFile, "url ");
        writeU32(1);
    }
    if (isAudio) writeAudioStbl(); else writeVideoStbl();
}

void Muxer::writeVideoStbl() {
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
    // stts
    {
        BoxGuard g2(mFile, "stts");
        writeU32(0); writeU32(mVideoSamples.empty() ? 0 : 1);
        if (!mVideoSamples.empty()) {
            writeU32(static_cast<uint32_t>(mVideoSamples.size()));
            writeU32(mVideoSamples[0].duration);
        }
    }
    // stss (sync samples / keyframes)
    {
        std::vector<uint32_t> keyframes;
        for (uint32_t i = 0; i < mVideoSamples.size(); ++i) {
            if (mVideoSamples[i].isKeyframe) keyframes.push_back(i + 1);
        }
        if (!keyframes.empty()) {
            BoxGuard g2(mFile, "stss");
            writeU32(0); writeU32(static_cast<uint32_t>(keyframes.size()));
            for (auto k : keyframes) writeU32(k);
        }
    }
    // stsc
    {
        BoxGuard g2(mFile, "stsc");
        writeU32(0); writeU32(1);
        writeU32(1); writeU32(static_cast<uint32_t>(mVideoSamples.size())); writeU32(1);
    }
    // stsz
    {
        BoxGuard g2(mFile, "stsz");
        writeU32(0); writeU32(0);
        writeU32(static_cast<uint32_t>(mVideoSamples.size()));
        for (const auto& s : mVideoSamples) writeU32(s.size);
    }
    // stco
    {
        BoxGuard g2(mFile, "stco");
        writeU32(0); writeU32(static_cast<uint32_t>(mVideoSamples.size()));
        for (const auto& s : mVideoSamples) writeU32(static_cast<uint32_t>(s.offset));
    }
}

void Muxer::writeAudioStbl() {
    BoxGuard g(mFile, "stbl");
    {
        BoxGuard g2(mFile, "stsd");
        writeU32(0); writeU32(1);
        {
            BoxGuard g3(mFile, "mp4a");
            for (int i = 0; i < 6; ++i) mFile.put(0);
            writeU16(1); // data ref index
            writeU32(0); writeU32(0); // reserved
            writeU16(mAudioChannels);
            writeU16(16); // sample size
            writeU16(0); // compression
            writeU16(0); // packet size
            writeU32(mAudioSampleRate << 16);
            // esds box
            if (!mAacConfig.empty()) {
                BoxGuard g4(mFile, "esds");
                writeU32(0); // version
                // ES_Descriptor
                mFile.put(0x03); // tag
                uint8_t esSize = 23 + mAacConfig.size();
                mFile.put(esSize);
                writeU16(1); // ES_ID
                mFile.put(0); // flags
                // DecoderConfigDescriptor
                mFile.put(0x04); // tag
                uint8_t dcSize = 15 + mAacConfig.size();
                mFile.put(dcSize);
                mFile.put(0x40); // objectTypeIndication = AAC
                mFile.put(0x15); // streamType = audio
                mFile.put(0); mFile.put(0); mFile.put(0); // bufferSizeDB
                writeU32(128000); // maxBitrate
                writeU32(128000); // avgBitrate
                // DecoderSpecificInfo
                mFile.put(0x05);
                mFile.put(mAacConfig.size());
                mFile.write(reinterpret_cast<const char*>(mAacConfig.data()), mAacConfig.size());
                // SLConfigDescriptor
                mFile.put(0x06); mFile.put(0x01); mFile.put(0x02);
            }
        }
    }
    // stts
    {
        BoxGuard g2(mFile, "stts");
        writeU32(0); writeU32(mAudioSamples.empty() ? 0 : 1);
        if (!mAudioSamples.empty()) {
            writeU32(static_cast<uint32_t>(mAudioSamples.size()));
            writeU32(mAudioSamples[0].duration);
        }
    }
    // stsc
    {
        BoxGuard g2(mFile, "stsc");
        writeU32(0); writeU32(1);
        writeU32(1); writeU32(static_cast<uint32_t>(mAudioSamples.size())); writeU32(1);
    }
    // stsz
    {
        BoxGuard g2(mFile, "stsz");
        writeU32(0); writeU32(0);
        writeU32(static_cast<uint32_t>(mAudioSamples.size()));
        for (const auto& s : mAudioSamples) writeU32(s.size);
    }
    // stco
    {
        BoxGuard g2(mFile, "stco");
        writeU32(0); writeU32(static_cast<uint32_t>(mAudioSamples.size()));
        for (const auto& s : mAudioSamples) writeU32(static_cast<uint32_t>(s.offset));
    }
}

} // namespace CleanCam
