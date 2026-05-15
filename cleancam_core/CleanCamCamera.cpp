#include "CleanCamCamera.h"
#include <android/log.h>

#define LOG_TAG "CleanCamCamera"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

namespace CleanCam {

Camera::Camera() : mManager(nullptr), mDevice(nullptr), mCaptureSession(nullptr) {
    mDeviceCallbacks.context = this;
    mDeviceCallbacks.onDisconnected = onDeviceDisconnected;
    mDeviceCallbacks.onError = onDeviceError;
}

Camera::~Camera() {
    stop();
}

bool Camera::open() {
    mManager = ACameraManager_create();
    if (!mManager) return false;

    ACameraIdList* cameraIdList = nullptr;
    camera_status_t status = ACameraManager_getCameraIdList(mManager, &cameraIdList);
    if (status != ACAMERA_OK || !cameraIdList) return false;

    // Pick the first camera (usually the back camera)
    mCameraId = cameraIdList->cameraIds[0];
    LOGD("Found camera: %s", mCameraId.c_str());

    status = ACameraManager_openCamera(mManager, mCameraId.c_str(), &mDeviceCallbacks, &mDevice);
    ACameraManager_deleteCameraIdList(cameraIdList);

    return (status == ACAMERA_OK);
}

bool Camera::startPreview(ANativeWindow* window) {
    if (!mDevice || !window) return false;

    camera_status_t status;

    // 1. Prepare capture request
    status = ACameraDevice_createCaptureRequest(mDevice, TEMPLATE_PREVIEW, &mCaptureRequest);
    
    // 2. Prepare output target
    ANativeWindow_acquire(window);
    status = ACameraOutputTarget_create(window, &mOutputTarget);
    ACaptureRequest_addTarget(mCaptureRequest, mOutputTarget);

    // 3. Prepare session output
    ACaptureSessionOutput_create(window, &mSessionOutput);
    ACaptureSessionOutputContainer_create(&mOutputContainer);
    ACaptureSessionOutputContainer_add(mOutputContainer, mSessionOutput);

    // 4. Create capture session
    // This is asynchronous, but for this basic test we'll assume it works
    status = ACameraDevice_createCaptureSession(mDevice, mOutputContainer, nullptr, &mCaptureSession);

    // 5. Start repeating request
    status = ACameraCaptureSession_setRepeatingRequest(mCaptureSession, nullptr, 1, &mCaptureRequest, nullptr);

    return (status == ACAMERA_OK);
}

void Camera::stop() {
    if (mCaptureSession) {
        ACameraCaptureSession_stopRepeating(mCaptureSession);
        ACameraCaptureSession_close(mCaptureSession);
        mCaptureSession = nullptr;
    }
    if (mDevice) {
        ACameraDevice_close(mDevice);
        mDevice = nullptr;
    }
    if (mManager) {
        ACameraManager_delete(mManager);
        mManager = nullptr;
    }
}

void Camera::onDeviceDisconnected(void* context, ACameraDevice* device) {
    LOGD("Camera disconnected");
}

void Camera::onDeviceError(void* context, ACameraDevice* device, int error) {
    LOGE("Camera error: %d", error);
}

} // namespace CleanCam
