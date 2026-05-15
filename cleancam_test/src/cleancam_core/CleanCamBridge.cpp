#include "CleanCamMuxer.h"
#include "CleanCamParser.h"
#include "CleanCamCamera.h"
#include "CleanCamRecordingSession.h"
#include "CleanCamEditor.h"
#include "ICameraEngine.h"
#include "CameraEngineAndroid.h"

#include "CleanCamAudioRecorder.h"
#include "CleanCamAudioEncoder.h"
#include <android/native_window_jni.h>
#include <string>
#include <fstream>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#include <filesystem>
#define LOG_TAG "CleanCamBridge"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static uint64_t gStorageThresholdBytes = 200ULL * 1024ULL * 1024ULL; // default 200 MiB
#else
#define LOGI(...) printf(__VA_ARGS__)
#define LOGD(...) printf(__VA_ARGS__)
#define LOGE(...) fprintf(stderr, __VA_ARGS__)
#endif

#if defined(_WIN32)
#define FFI_EXPORT __declspec(dllexport)
#else
#define FFI_EXPORT __attribute__((visibility("default"))) __attribute__((used))
#endif

// ═══════════════════════════════════════════════════════════════
// Global instances
// ═══════════════════════════════════════════════════════════════
static CleanCam::ICameraEngine*  gEngine   = nullptr;
static CleanCam::RecordingSession*  gSession = nullptr;
static CleanCam::Editor*            gEditor  = nullptr;
static CleanCam::AudioRecorder*     gAudioRec = nullptr;

extern "C" {

// ═══════════════════════════════════════════════════════════════
// Logic Test (existing)
// ═══════════════════════════════════════════════════════════════
FFI_EXPORT int test_cleancam_logic(const char* cache_dir) {
    LOGI("CleanCam Logic Test: %s", cache_dir);
    std::string out = std::string(cache_dir) + "/test_video.mp4";
    std::string merge = std::string(cache_dir) + "/merged_video.mp4";

    CleanCam::Muxer muxer;
    if (!muxer.open(out)) return -1;
    std::vector<uint8_t> dummy = {0x00,0x00,0x00,0x01,0x67,0x42,0x00,0x1f};
    for (int i = 0; i < 30; ++i) muxer.addVideoSample(dummy.data(), dummy.size(), 1000, (i==0));
    muxer.close();

    CleanCam::Parser parser;
    if (parser.parse(out)) {
        CleanCam::Muxer m2;
        if (m2.open(merge)) {
            std::ifstream src(out, std::ios::binary);
            for (const auto& s : parser.getSamples()) {
                std::vector<uint8_t> buf(s.size);
                src.seekg(s.offset); src.read((char*)buf.data(), s.size);
                m2.addVideoSample(buf.data(), s.size, s.duration, s.isKeyframe);
            }
            m2.close();
            return 1;
        }
    }
    return 0;
}

// ═══════════════════════════════════════════════════════════════
// Camera (Phase 1)
// ═══════════════════════════════════════════════════════════════
FFI_EXPORT int camera_open() {
    if (!gEngine) gEngine = CleanCam::createCameraEngine();
    // Camera::open is now part of the engine; use a dummy camera id 0.
    return gEngine->openCamera(0) ? 1 : 0;
}

FFI_EXPORT void camera_stop() {
    if (gEngine) { gEngine->closeCamera(); delete gEngine; gEngine = nullptr; }
}

FFI_EXPORT void camera_flip() {
    if (gEngine) {
        auto* androidEngine = static_cast<CleanCam::CameraEngineAndroid*>(gEngine);
        if (androidEngine->getCamera()) {
            androidEngine->getCamera()->flip();
        }
    }
}


FFI_EXPORT void camera_set_flash(int mode) {
    if (gEngine) gEngine->setFlashMode(mode);
}

FFI_EXPORT int camera_get_flash() {
    if (!gEngine) return 0;
    auto* androidEngine = static_cast<CleanCam::CameraEngineAndroid*>(gEngine);
    return androidEngine->getCamera() ? static_cast<int>(androidEngine->getCamera()->getFlashMode()) : 0;
}


FFI_EXPORT void camera_set_zoom(float level) {
    if (gEngine) gEngine->setZoom(level);
}

FFI_EXPORT float camera_get_zoom() {
    if (!gEngine) return 1.0f;
    auto* androidEngine = static_cast<CleanCam::CameraEngineAndroid*>(gEngine);
    return androidEngine->getCamera() ? androidEngine->getCamera()->getZoom() : 1.0f;
}


FFI_EXPORT float camera_get_max_zoom() {
    return gEngine ? gEngine->getMaxZoom() : 1.0f;
}

FFI_EXPORT void camera_set_exposure(int ev) {
    if (gEngine) gEngine->setExposure(ev);
}

FFI_EXPORT void camera_focus_at(float x, float y) {
    if (gEngine) gEngine->focusAt(x, y);
}

FFI_EXPORT void camera_set_resolution(int w, int h) {
    if (gEngine) gEngine->setResolution(w, h);
}

FFI_EXPORT int camera_get_sensor_orientation() {
    if (!gEngine) return 0;
    auto* androidEngine = static_cast<CleanCam::CameraEngineAndroid*>(gEngine);
    return androidEngine->getCamera() ? androidEngine->getCamera()->getSensorOrientation() : 0;
}

FFI_EXPORT int camera_is_front() {
    if (!gEngine) return 0;
    auto* androidEngine = static_cast<CleanCam::CameraEngineAndroid*>(gEngine);
    return androidEngine->getCamera() ? (androidEngine->getCamera()->isFrontCamera() ? 1 : 0) : 0;
}



// ── Recording (direct) ───────────────────────────────────────
FFI_EXPORT int camera_start_recording(const char* path) {
    if (!gEngine) return 0;
    return gEngine->startRecording(path) ? 1 : 0;
}

FFI_EXPORT void camera_stop_recording() {
    if (gEngine) gEngine->stopRecording();
}

// ── Photo Capture (Phase 3) ──────────────────────────────────
FFI_EXPORT int camera_capture_photo(const char* path) {
    if (!gEngine) return 0;
    return gEngine->capturePhoto(path) ? 1 : 0;
}

// ═══════════════════════════════════════════════════════════════
// Recording Session (Phase 2)
// ═══════════════════════════════════════════════════════════════
FFI_EXPORT int session_create(const char* sessionDir) {
    if (!gEngine) return 0;
    if (gSession) { gSession->destroy(); delete gSession; }
    gSession = new CleanCam::RecordingSession();
    auto* androidEngine = static_cast<CleanCam::CameraEngineAndroid*>(gEngine);
    return gSession->create(sessionDir, androidEngine->getCamera()) ? 1 : 0;
}


FFI_EXPORT int session_start_clip() {
    return (gSession && gSession->startClip()) ? 1 : 0;
}

FFI_EXPORT void session_stop_clip() {
    if (gSession) gSession->stopClip();
}

FFI_EXPORT void session_delete_last_clip() {
    if (gSession) gSession->deleteLastClip();
}

FFI_EXPORT int session_get_clip_count() {
    return gSession ? gSession->getClipCount() : 0;
}

FFI_EXPORT int64_t session_get_total_duration_ms() {
    return gSession ? (int64_t)gSession->getTotalDurationMs() : 0;
}

FFI_EXPORT int session_merge(const char* outputPath) {
    return (gSession && gSession->mergeAllClips(outputPath)) ? 1 : 0;
}

FFI_EXPORT void session_set_max_duration(int64_t ms) {
    if (gSession) gSession->setMaxDurationMs((uint64_t)ms);
}

FFI_EXPORT void session_destroy() {
    if (gSession) { gSession->destroy(); delete gSession; gSession = nullptr; }
}

// ═══════════════════════════════════════════════════════════════
// Editor (Phase 4)
// ═══════════════════════════════════════════════════════════════
FFI_EXPORT int editor_trim(const char* input, const char* output, int64_t startMs, int64_t endMs) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return gEditor->trim(input, output, startMs, endMs) ? 1 : 0;
}

FFI_EXPORT int editor_merge(const char** inputs, int count, const char* output) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return gEditor->merge(inputs, count, output) ? 1 : 0;
}

FFI_EXPORT int editor_change_speed(const char* input, const char* output, float factor) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return gEditor->changeSpeed(input, output, factor) ? 1 : 0;
}

FFI_EXPORT int editor_mute_video(const char* input, const char* output) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return gEditor->muteVideo(input, output) ? 1 : 0;
}

FFI_EXPORT int64_t editor_get_duration_ms(const char* path) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return (int64_t)gEditor->getVideoInfo(path).durationMs;
}

FFI_EXPORT int editor_get_width(const char* path) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return (int)gEditor->getVideoInfo(path).width;
}

FFI_EXPORT int editor_get_height(const char* path) {
    if (!gEditor) gEditor = new CleanCam::Editor();
    return (int)gEditor->getVideoInfo(path).height;
}

// ═══════════════════════════════════════════════════════════════
// Audio (Phase 5)
// ═══════════════════════════════════════════════════════════════
FFI_EXPORT int audio_start_recording(int sampleRate, int channels) {
    if (!gAudioRec) gAudioRec = new CleanCam::AudioRecorder();
    return gAudioRec->start(sampleRate, channels) ? 1 : 0;
}

FFI_EXPORT void audio_stop_recording() {
    if (gAudioRec) gAudioRec->stop();
}

FFI_EXPORT int audio_is_recording() {
    return (gAudioRec && gAudioRec->isRecording()) ? 1 : 0;
}

// ═══════════════════════════════════════════════════════════════
// JNI Bridge for CleanCamView (Kotlin <-> C++)
// ═══════════════════════════════════════════════════════════════
extern "C" JNIEXPORT void JNICALL
Java_com_cleancam_test_cleancam_1test_CleanCamView_startNativeCamera(JNIEnv* env, jobject thiz, jobject surface) {
    LOGD("JNI: startNativeCamera");
    if (!gEngine) gEngine = CleanCam::createCameraEngine();
    gEngine->openCamera(0);
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    gEngine->startPreview(window);
}


extern "C" JNIEXPORT void JNICALL
Java_com_cleancam_test_cleancam_1test_CleanCamView_stopNativeCamera(JNIEnv* env, jobject thiz) {
    if (gEngine) gEngine->closeCamera();
}

// Storage warning utilities
FFI_EXPORT void storage_set_threshold_mb(int mb) {
    gStorageThresholdBytes = static_cast<uint64_t>(mb) * 1024ULL * 1024ULL;
    LOGD("Storage threshold set to %lu bytes", (unsigned long)gStorageThresholdBytes);
}


FFI_EXPORT int storage_is_low(const char* path) {
    try {
        std::filesystem::space_info si = std::filesystem::space(path);
        LOGD("Free space: %llu, threshold: %llu", si.free, gStorageThresholdBytes);
        return si.free < gStorageThresholdBytes ? 1 : 0;
    } catch (const std::exception& e) {
        LOGE("Storage check error: %s", e.what());
        return 0;
    }
}

} // extern "C"
