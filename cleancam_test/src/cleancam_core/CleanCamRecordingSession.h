#ifndef CLEAN_CAM_RECORDING_SESSION_H
#define CLEAN_CAM_RECORDING_SESSION_H

#include <string>
#include <vector>
#include <cstdint>

namespace CleanCam {

class Camera;

class RecordingSession {
public:
    RecordingSession();
    ~RecordingSession();

    bool create(const std::string& sessionDir, Camera* camera);
    void destroy();

    bool startClip();
    void stopClip();
    void deleteLastClip();

    int getClipCount() const;
    uint64_t getClipDurationMs(int index) const;
    uint64_t getTotalDurationMs() const;

    bool mergeAllClips(const char* outputPath);

    void setMaxDurationMs(uint64_t maxMs) { mMaxDurationMs = maxMs; }
    uint64_t getMaxDurationMs() const { return mMaxDurationMs; }
    bool isRecording() const { return mIsRecording; }

    const std::string& getClipPath(int index) const;

private:
    struct ClipInfo {
        std::string filepath;
        uint64_t durationMs;
    };

    std::vector<ClipInfo> mClips;
    std::string mSessionDir;
    Camera* mCamera;
    uint64_t mMaxDurationMs;
    bool mIsRecording;
    int mClipCounter;
};

} // namespace CleanCam

#endif // CLEAN_CAM_RECORDING_SESSION_H
