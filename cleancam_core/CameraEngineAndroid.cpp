#include "CameraEngineAndroid.h"
#include "CleanCamMuxer.h"
#include "CleanCamParser.h"
#include "CleanCamBridge.h"
#include <android/log.h>

#define LOG_TAG "CameraEngineAndroid"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace CleanCam {

CameraEngineAndroid::CameraEngineAndroid() : mCamera(nullptr) {}
CameraEngineAndroid::~CameraEngineAndroid() { closeCamera(); }

bool CameraEngineAndroid::openCamera(int cameraId) {
    if (mCamera) return true;
    mCamera = new Camera();
    // The existing Camera class chooses front/back based on id; we ignore cameraId for now.
    bool ok = mCamera->open();
    if (!ok) { delete mCamera; mCamera = nullptr; }
    LOGD("openCamera result=%d", ok);
    return ok;
}

void CameraEngineAndroid::closeCamera() {
    if (mCamera) { mCamera->stop(); delete mCamera; mCamera = nullptr; }
    LOGD("closeCamera called");
}

bool CameraEngineAndroid::startPreview(void* nativeWindow) {
    if (!mCamera) return false;
    ANativeWindow* win = static_cast<ANativeWindow*>(nativeWindow);
    mCamera->startPreview(win);
    LOGD("startPreview");
    return true;
}

void CameraEngineAndroid::stopPreview() {
    if (mCamera) mCamera->stop();
    LOGD("stopPreview");
}

bool CameraEngineAndroid::startRecording(const std::string& outputPath) {
    if (!mCamera) return false;
    bool ok = mCamera->startRecording(outputPath.c_str());
    LOGD("startRecording %s -> %d", outputPath.c_str(), ok);
    return ok;
}

void CameraEngineAndroid::stopRecording() {
    if (mCamera) mCamera->stopRecording();
    LOGD("stopRecording");
}

bool CameraEngineAndroid::capturePhoto(const std::string& outputPath) {
    if (!mCamera) return false;
    bool ok = mCamera->capturePhoto(outputPath.c_str());
    LOGD("capturePhoto %s -> %d", outputPath.c_str(), ok);
    return ok;
}

bool CameraEngineAndroid::setResolution(int width, int height) {
    if (!mCamera) return false;
    mCamera->setResolution(width, height);
    LOGD("setResolution %dx%d", width, height);
    return true;
}

bool CameraEngineAndroid::setFlashMode(int mode) {
    if (!mCamera) return false;
    mCamera->setFlashMode(static_cast<FlashMode>(mode));
    LOGD("setFlashMode %d", mode);
    return true;
}

bool CameraEngineAndroid::setZoom(float level) {
    if (!mCamera) return false;
    mCamera->setZoom(level);
    LOGD("setZoom %f", level);
    return true;
}

bool CameraEngineAndroid::setExposure(int ev) {
    if (!mCamera) return false;
    mCamera->setExposureCompensation(ev);
    LOGD("setExposure %d", ev);
    return true;
}

bool CameraEngineAndroid::focusAt(float x, float y) {
    if (!mCamera) return false;
    mCamera->focusAt(x, y);
    LOGD("focusAt %f %f", x, y);
    return true;
}

bool CameraEngineAndroid::getCurrentResolution(int& width, int& height) {
    if (!mCamera) return false;
    width = mCamera->getResolutionWidth();
    height = mCamera->getResolutionHeight();
    LOGD("getCurrentResolution %dx%d", width, height);
    return true;
}

float CameraEngineAndroid::getMaxZoom() const {
    if (!mCamera) return 1.0f;
    return mCamera->getMaxZoom();
}

} // namespace CleanCam
