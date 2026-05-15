#include "CleanCamEditor.h"
#include "CleanCamParser.h"
#include "CleanCamMuxer.h"
#include <fstream>
#include <cmath>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCamEditor"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#include <cstdio>
#define LOGD(...) printf(__VA_ARGS__)
#define LOGE(...) fprintf(stderr, __VA_ARGS__)
#endif

namespace CleanCam {

Editor::Editor() {}
Editor::~Editor() {}

VideoInfo Editor::getVideoInfo(const char* path) {
    VideoInfo info = {0, 0, 0, 0, 0};
    Parser parser;
    if (parser.parse(path)) {
        info.width = parser.getWidth();
        info.height = parser.getHeight();
        info.durationMs = parser.getDurationMs();
        info.frameCount = parser.getFrameCount();
        info.timeScale = parser.getTimeScale();
    }
    return info;
}

bool Editor::trim(const char* inputPath, const char* outputPath,
                  uint64_t startMs, uint64_t endMs) {
    Parser parser;
    if (!parser.parse(inputPath)) { LOGE("Trim: parse failed"); return false; }

    const auto& samples = parser.getVideoSamples();
    uint32_t timeScale = parser.getTimeScale();
    if (timeScale == 0) timeScale = 30000;

    // Find sample range by accumulating time
    uint64_t accMs = 0;
    int startIdx = -1, endIdx = -1;
    for (size_t i = 0; i < samples.size(); ++i) {
        uint64_t sampleMs = (uint64_t)samples[i].duration * 1000 / timeScale;
        if (startIdx < 0 && accMs + sampleMs > startMs) startIdx = (int)i;
        accMs += sampleMs;
        if (accMs >= endMs) { endIdx = (int)i; break; }
    }
    if (startIdx < 0) startIdx = 0;
    if (endIdx < 0) endIdx = (int)samples.size() - 1;

    // Ensure we start on a keyframe (search backwards)
    for (int i = startIdx; i >= 0; --i) {
        if (samples[i].isKeyframe) { startIdx = i; break; }
    }

    LOGD("Trim: samples [%d..%d] of %zu", startIdx, endIdx, samples.size());

    Muxer muxer;
    muxer.setDimensions(parser.getWidth(), parser.getHeight());
    muxer.setTimeScale(timeScale);
    if (!muxer.open(outputPath)) { LOGE("Trim: muxer open failed"); return false; }

    std::ifstream source(inputPath, std::ios::binary);
    for (int i = startIdx; i <= endIdx; ++i) {
        std::vector<uint8_t> buf(samples[i].size);
        source.seekg(samples[i].offset, std::ios::beg);
        source.read(reinterpret_cast<char*>(buf.data()), samples[i].size);
        muxer.addVideoSample(buf.data(), samples[i].size, samples[i].duration, samples[i].isKeyframe);
    }

    // Also copy audio in range if present
    if (parser.hasAudio()) {
        const auto& audioSamples = parser.getAudioSamples();
        muxer.setAudioConfig(parser.getAudioSampleRate(), parser.getAudioChannels(),
                             parser.getAacConfig().data(), parser.getAacConfig().size());
        uint32_t audioTs = parser.getAudioSampleRate();
        uint64_t audioAccMs = 0;
        for (const auto& as : audioSamples) {
            uint64_t asMs = audioTs > 0 ? ((uint64_t)as.duration * 1000 / audioTs) : 0;
            if (audioAccMs + asMs > startMs && audioAccMs < endMs) {
                std::vector<uint8_t> buf(as.size);
                source.seekg(as.offset, std::ios::beg);
                source.read(reinterpret_cast<char*>(buf.data()), as.size);
                muxer.addAudioSample(buf.data(), as.size, as.duration);
            }
            audioAccMs += asMs;
        }
    }

    muxer.close();
    return true;
}

bool Editor::merge(const char** inputPaths, int count, const char* outputPath) {
    if (count <= 0) return false;

    Muxer muxer;
    bool firstFile = true;

    for (int f = 0; f < count; ++f) {
        Parser parser;
        if (!parser.parse(inputPaths[f])) {
            LOGE("Merge: parse failed for %s", inputPaths[f]); continue;
        }

        if (firstFile) {
            muxer.setDimensions(parser.getWidth(), parser.getHeight());
            muxer.setTimeScale(parser.getTimeScale());
            if (parser.hasAudio()) {
                muxer.setAudioConfig(parser.getAudioSampleRate(), parser.getAudioChannels(),
                                     parser.getAacConfig().data(), parser.getAacConfig().size());
            }
            if (!muxer.open(outputPath)) { LOGE("Merge: muxer open failed"); return false; }
            firstFile = false;
        }

        std::ifstream source(inputPaths[f], std::ios::binary);
        for (const auto& s : parser.getVideoSamples()) {
            std::vector<uint8_t> buf(s.size);
            source.seekg(s.offset, std::ios::beg);
            source.read(reinterpret_cast<char*>(buf.data()), s.size);
            muxer.addVideoSample(buf.data(), s.size, s.duration, s.isKeyframe);
        }
        if (parser.hasAudio()) {
            for (const auto& as : parser.getAudioSamples()) {
                std::vector<uint8_t> buf(as.size);
                source.seekg(as.offset, std::ios::beg);
                source.read(reinterpret_cast<char*>(buf.data()), as.size);
                muxer.addAudioSample(buf.data(), as.size, as.duration);
            }
        }
    }

    if (!firstFile) muxer.close();
    LOGD("Merged %d files -> %s", count, outputPath);
    return !firstFile;
}

bool Editor::changeSpeed(const char* inputPath, const char* outputPath, float speedFactor) {
    if (speedFactor <= 0.0f) return false;

    Parser parser;
    if (!parser.parse(inputPath)) { LOGE("Speed: parse failed"); return false; }

    Muxer muxer;
    muxer.setDimensions(parser.getWidth(), parser.getHeight());
    muxer.setTimeScale(parser.getTimeScale());
    if (!muxer.open(outputPath)) return false;

    std::ifstream source(inputPath, std::ios::binary);
    for (const auto& s : parser.getVideoSamples()) {
        std::vector<uint8_t> buf(s.size);
        source.seekg(s.offset, std::ios::beg);
        source.read(reinterpret_cast<char*>(buf.data()), s.size);
        uint32_t newDuration = (uint32_t)std::round(s.duration / speedFactor);
        if (newDuration == 0) newDuration = 1;
        muxer.addVideoSample(buf.data(), s.size, newDuration, s.isKeyframe);
    }
    // Audio speed change not supported (would need re-encoding with pitch shift)

    muxer.close();
    LOGD("Speed changed %.2fx: %s -> %s", speedFactor, inputPath, outputPath);
    return true;
}

bool Editor::muteVideo(const char* inputPath, const char* outputPath) {
    Parser parser;
    if (!parser.parse(inputPath)) { LOGE("Mute: parse failed"); return false; }

    Muxer muxer;
    muxer.setDimensions(parser.getWidth(), parser.getHeight());
    muxer.setTimeScale(parser.getTimeScale());
    // Don't set audio config = no audio track
    if (!muxer.open(outputPath)) return false;

    std::ifstream source(inputPath, std::ios::binary);
    for (const auto& s : parser.getVideoSamples()) {
        std::vector<uint8_t> buf(s.size);
        source.seekg(s.offset, std::ios::beg);
        source.read(reinterpret_cast<char*>(buf.data()), s.size);
        muxer.addVideoSample(buf.data(), s.size, s.duration, s.isKeyframe);
    }

    muxer.close();
    LOGD("Muted video: %s -> %s", inputPath, outputPath);
    return true;
}

} // namespace CleanCam
