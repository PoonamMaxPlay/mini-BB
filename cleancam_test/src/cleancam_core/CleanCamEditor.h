#ifndef CLEAN_CAM_EDITOR_H
#define CLEAN_CAM_EDITOR_H

#include <string>
#include <vector>
#include <cstdint>

namespace CleanCam {

struct VideoInfo {
    uint32_t width;
    uint32_t height;
    uint64_t durationMs;
    uint32_t frameCount;
    uint32_t timeScale;
};

class Editor {
public:
    Editor();
    ~Editor();

    // Trim: extract [startMs, endMs] range — no re-encode
    bool trim(const char* inputPath, const char* outputPath,
              uint64_t startMs, uint64_t endMs);

    // Merge: concatenate multiple videos — no re-encode
    bool merge(const char** inputPaths, int count, const char* outputPath);

    // Speed: change playback speed — no re-encode (adjusts durations)
    bool changeSpeed(const char* inputPath, const char* outputPath, float speedFactor);

    // Mute: strip audio track from video
    bool muteVideo(const char* inputPath, const char* outputPath);

    // Get video info
    VideoInfo getVideoInfo(const char* path);
};

} // namespace CleanCam

#endif // CLEAN_CAM_EDITOR_H
