#include "CleanCamRecordingSession.h"
#include "CleanCamCamera.h"
#include "CleanCamParser.h"
#include "CleanCamMuxer.h"
#include <fstream>
#include <sys/stat.h>
#include <cstdio>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCamSession"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#else
#define LOGD(...) printf(__VA_ARGS__)
#define LOGE(...) fprintf(stderr, __VA_ARGS__)
#endif

namespace CleanCam {

static const std::string sEmptyString;

RecordingSession::RecordingSession()
    : mCamera(nullptr), mMaxDurationMs(60000), mIsRecording(false), mClipCounter(0) {}

RecordingSession::~RecordingSession() { destroy(); }

bool RecordingSession::create(const std::string& sessionDir, Camera* camera) {
    mSessionDir = sessionDir;
    mCamera = camera;
    mClips.clear();
    mClipCounter = 0;
    mIsRecording = false;
    mkdir(sessionDir.c_str(), 0755);
    LOGD("Session created: %s", sessionDir.c_str());
    return true;
}

void RecordingSession::destroy() {
    if (mIsRecording) stopClip();
    mClips.clear();
    mCamera = nullptr;
}

bool RecordingSession::startClip() {
    if (!mCamera || mIsRecording) return false;
    if (mMaxDurationMs > 0 && getTotalDurationMs() >= mMaxDurationMs) {
        LOGD("Max duration reached"); return false;
    }

    std::string path = mSessionDir + "/clip_" + std::to_string(mClipCounter++) + ".mp4";
    if (mCamera->startRecording(path.c_str())) {
        ClipInfo clip;
        clip.filepath = path;
        clip.durationMs = 0;
        mClips.push_back(clip);
        mIsRecording = true;
        LOGD("Clip started: %s", path.c_str());
        return true;
    }
    return false;
}

void RecordingSession::stopClip() {
    if (!mCamera || !mIsRecording) return;
    mCamera->stopRecording();
    mIsRecording = false;

    // Calculate duration from the saved file
    if (!mClips.empty()) {
        Parser parser;
        if (parser.parse(mClips.back().filepath)) {
            mClips.back().durationMs = parser.getDurationMs();
            LOGD("Clip stopped: %llu ms", mClips.back().durationMs);
        }
    }
}

void RecordingSession::deleteLastClip() {
    if (mClips.empty()) return;
    if (mIsRecording) stopClip();
    std::string path = mClips.back().filepath;
    mClips.pop_back();
    remove(path.c_str());
    LOGD("Deleted clip: %s, remaining: %d", path.c_str(), (int)mClips.size());
}

int RecordingSession::getClipCount() const { return static_cast<int>(mClips.size()); }

uint64_t RecordingSession::getClipDurationMs(int index) const {
    if (index < 0 || index >= (int)mClips.size()) return 0;
    return mClips[index].durationMs;
}

uint64_t RecordingSession::getTotalDurationMs() const {
    uint64_t total = 0;
    for (const auto& c : mClips) total += c.durationMs;
    return total;
}

const std::string& RecordingSession::getClipPath(int index) const {
    if (index < 0 || index >= (int)mClips.size()) return sEmptyString;
    return mClips[index].filepath;
}

bool RecordingSession::mergeAllClips(const char* outputPath) {
    if (mClips.empty()) return false;
    if (mClips.size() == 1) {
        // Just copy the single clip
        std::ifstream src(mClips[0].filepath, std::ios::binary);
        std::ofstream dst(outputPath, std::ios::binary);
        dst << src.rdbuf();
        return true;
    }

    Muxer muxer;
    if (!muxer.open(outputPath)) { LOGE("Merge muxer open failed"); return false; }

    for (const auto& clip : mClips) {
        Parser parser;
        if (!parser.parse(clip.filepath)) { LOGE("Failed to parse clip: %s", clip.filepath.c_str()); continue; }

        if (muxer.getWidth() == 1920 && parser.getWidth() > 0) {
            muxer.setDimensions(parser.getWidth(), parser.getHeight());
        }

        std::ifstream source(clip.filepath, std::ios::binary);
        const auto& samples = parser.getVideoSamples();
        for (const auto& s : samples) {
            std::vector<uint8_t> buffer(s.size);
            source.seekg(s.offset, std::ios::beg);
            source.read(reinterpret_cast<char*>(buffer.data()), s.size);
            muxer.addVideoSample(buffer.data(), s.size, s.duration, s.isKeyframe);
        }
    }

    muxer.close();
    LOGD("Merged %d clips -> %s", (int)mClips.size(), outputPath);
    return true;
}

} // namespace CleanCam
