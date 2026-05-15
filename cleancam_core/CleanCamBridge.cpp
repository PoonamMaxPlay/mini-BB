#include "CleanCamMuxer.h"
#include "CleanCamParser.h"
#include "CleanCamCamera.h"
#include <android/native_window_jni.h>
#include <string>
#include <fstream>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#define LOG_TAG "CleanCam"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#else
#define LOGI(...) std::cout << __VA_ARGS__ << std::endl
#endif

#if defined(_WIN32)
#define FFI_EXPORT __declspec(dllexport)
#else
#define FFI_EXPORT __attribute__((visibility("default"))) __attribute__((used))
#endif

extern "C" {

FFI_EXPORT int test_cleancam_logic(const char* cache_dir) {
    LOGI("Starting CleanCam Logic Test in: %s", cache_dir);
    
    std::string output_path = std::string(cache_dir) + "/test_video.mp4";
    std::string merge_path = std::string(cache_dir) + "/merged_video.mp4";

    CleanCam::Muxer muxer;
    if (!muxer.open(output_path)) {
        LOGI("Muxer open failed for: %s", output_path.c_str());
        return -1;
    }

    std::vector<uint8_t> dummyFrame = {0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1f};
    for (int i = 0; i < 30; ++i) {
        muxer.addVideoSample(dummyFrame.data(), dummyFrame.size(), 1000, (i == 0));
    }
    muxer.close();
    LOGI("Initial video created.");

    CleanCam::Parser parser;
    if (parser.parse(output_path)) {
        LOGI("Parser successfully read %zu samples.", parser.getSamples().size());
        
        const auto& samples = parser.getSamples();
        CleanCam::Muxer mergedMuxer;
        if (mergedMuxer.open(merge_path)) {
            std::ifstream source(output_path, std::ios::binary);
            for (const auto& s : samples) {
                std::vector<uint8_t> buffer(s.size);
                source.seekg(s.offset, std::ios::beg);
                source.read(reinterpret_cast<char*>(buffer.data()), s.size);
                mergedMuxer.addVideoSample(buffer.data(), s.size, s.duration, s.isKeyframe);
            }
            mergedMuxer.close();
            LOGI("Merge complete.");
            return 1;
        } else {
            LOGI("Merged muxer open failed.");
        }
    } else {
        LOGI("Parser failed to read the file.");
    }

    return 0;
}

static CleanCam::Camera* gCamera = nullptr;

FFI_EXPORT int camera_open() {
    if (!gCamera) gCamera = new CleanCam::Camera();
    return gCamera->open() ? 1 : 0;
}

FFI_EXPORT int camera_start_preview(jobject surface, JNIEnv* env) {
    if (!gCamera) return 0;
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    return gCamera->startPreview(window) ? 1 : 0;
}

FFI_EXPORT void camera_stop() {
    if (gCamera) {
        gCamera->stop();
        delete gCamera;
        gCamera = nullptr;
    }
}

// JNI Bridge for CleanCamView
extern "C" JNIEXPORT void JNICALL
Java_com_cleancam_test_cleancam_1test_CleanCamView_startNativeCamera(JNIEnv* env, jobject thiz, jobject surface) {
    if (!gCamera) gCamera = new CleanCam::Camera();
    gCamera->open();
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    gCamera->startPreview(window);
}

extern "C" JNIEXPORT void JNICALL
Java_com_cleancam_test_cleancam_1test_CleanCamView_stopNativeCamera(JNIEnv* env, jobject thiz) {
    if (gCamera) {
        gCamera->stop();
    }
}

}
