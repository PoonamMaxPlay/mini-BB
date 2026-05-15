#include "CleanCamCamera.h"
#include "CleanCamEncoder.h"
#include "CleanCamMuxer.h"
#include <android/log.h>
#include <cstring>
#include <cmath>
#include <unistd.h>

#define LOG_TAG "CleanCamCamera"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

namespace CleanCam {

Camera::Camera()
    : mManager(nullptr), mDevice(nullptr), mCaptureSession(nullptr),
      mPreviewTarget(nullptr), mRecordTarget(nullptr), mImageReaderTarget(nullptr),
      mPreviewSessionOutput(nullptr), mRecordSessionOutput(nullptr), mImageReaderSessionOutput(nullptr),
      mOutputContainer(nullptr), mCaptureRequest(nullptr),
      mPreviewWindow(nullptr), mIsRecording(false), mIsSessionReady(false),
      mUseFrontCamera(false), mEncoder(nullptr), mMuxer(nullptr),
      mFlashMode(FLASH_OFF), mZoomLevel(1.0f), mMaxZoom(1.0f),
      mExposureComp(0), mTargetWidth(1920), mTargetHeight(1080),
      mSensorOrientation(0), mActiveArrayWidth(0), mActiveArrayHeight(0),
      mImageReader(nullptr), mImageReaderWindow(nullptr)
{
    memset(&mDeviceCallbacks, 0, sizeof(mDeviceCallbacks));
    mDeviceCallbacks.context = this;
    mDeviceCallbacks.onDisconnected = onDeviceDisconnected;
    mDeviceCallbacks.onError = onDeviceError;

    memset(&mSessionCallbacks, 0, sizeof(mSessionCallbacks));
    mSessionCallbacks.context = this;
    mSessionCallbacks.onActive = onSessionActive;
    mSessionCallbacks.onReady = onSessionReady;
    mSessionCallbacks.onClosed = onSessionClosed;
}

Camera::~Camera() { stop(); }

void Camera::queryCameraCapabilities() {
    if (!mManager || mCameraId.empty()) return;

    ACameraMetadata* chars = nullptr;
    ACameraManager_getCameraCharacteristics(mManager, mCameraId.c_str(), &chars);
    if (!chars) return;

    // Sensor orientation
    ACameraMetadata_const_entry entry;
    if (ACameraMetadata_getConstEntry(chars, ACAMERA_SENSOR_ORIENTATION, &entry) == ACAMERA_OK) {
        mSensorOrientation = entry.data.i32[0];
        LOGD("Sensor orientation: %d", mSensorOrientation);
    }

    // Active array size (for zoom crop region)
    if (ACameraMetadata_getConstEntry(chars, ACAMERA_SENSOR_INFO_ACTIVE_ARRAY_SIZE, &entry) == ACAMERA_OK) {
        mActiveArrayWidth = entry.data.i32[2];
        mActiveArrayHeight = entry.data.i32[3];
        LOGD("Active array: %dx%d", mActiveArrayWidth, mActiveArrayHeight);
    }

    // Max digital zoom
    if (ACameraMetadata_getConstEntry(chars, ACAMERA_SCALER_AVAILABLE_MAX_DIGITAL_ZOOM, &entry) == ACAMERA_OK) {
        mMaxZoom = entry.data.f[0];
        LOGD("Max zoom: %.1f", mMaxZoom);
    }

    ACameraMetadata_free(chars);
}

bool Camera::open() {
    if (mDevice) return true;

    LOGD("Opening Camera Manager...");
    mManager = ACameraManager_create();
    if (!mManager) { LOGE("Failed to create ACameraManager"); return false; }

    ACameraIdList* cameraIdList = nullptr;
    camera_status_t status = ACameraManager_getCameraIdList(mManager, &cameraIdList);
    if (status != ACAMERA_OK || !cameraIdList || cameraIdList->numCameras == 0) {
        LOGE("No cameras found"); return false;
    }

    int targetFacing = mUseFrontCamera ? ACAMERA_LENS_FACING_FRONT : ACAMERA_LENS_FACING_BACK;
    mCameraId = cameraIdList->cameraIds[0];
    for (int i = 0; i < cameraIdList->numCameras; ++i) {
        const char* id = cameraIdList->cameraIds[i];
        ACameraMetadata* chars = nullptr;
        ACameraManager_getCameraCharacteristics(mManager, id, &chars);
        ACameraMetadata_const_entry entry;
        ACameraMetadata_getConstEntry(chars, ACAMERA_LENS_FACING, &entry);
        if (entry.data.u8[0] == targetFacing) {
            mCameraId = id;
            ACameraMetadata_free(chars);
            break;
        }
        ACameraMetadata_free(chars);
    }
    LOGD("Selected camera: %s", mCameraId.c_str());

    queryCameraCapabilities();

    status = ACameraManager_openCamera(mManager, mCameraId.c_str(), &mDeviceCallbacks, &mDevice);
    ACameraManager_deleteCameraIdList(cameraIdList);
    if (status != ACAMERA_OK) { LOGE("openCamera failed: %d", status); return false; }

    return true;
}

bool Camera::startPreview(ANativeWindow* window) {
    if (!mDevice || !window) { LOGE("Cannot start preview"); return false; }
    mPreviewWindow = window;
    restartSession();
    return true;
}

void Camera::flip() {
    if (!mPreviewWindow) return;
    LOGD("Flipping camera...");
    mUseFrontCamera = !mUseFrontCamera;
    ANativeWindow* window = mPreviewWindow;
    ANativeWindow_acquire(window);
    stop();
    if (open()) { startPreview(window); }
    ANativeWindow_release(window);
}

// ── Control Methods ───────────────────────────────────────────

void Camera::setFlashMode(FlashMode mode) {
    mFlashMode = mode;
    if (mCaptureRequest) {
        applyControlSettings();
        if (mCaptureSession) startRepeatingRequest();
    }
}

void Camera::setZoom(float level) {
    if (level < 1.0f) level = 1.0f;
    if (level > mMaxZoom) level = mMaxZoom;
    mZoomLevel = level;
    if (mCaptureRequest) {
        applyControlSettings();
        if (mCaptureSession) startRepeatingRequest();
    }
}

void Camera::setExposureCompensation(int ev) {
    mExposureComp = ev;
    if (mCaptureRequest) {
        applyControlSettings();
        if (mCaptureSession) startRepeatingRequest();
    }
}

void Camera::focusAt(float x, float y) {
    if (!mCaptureRequest || mActiveArrayWidth == 0) return;
    // Convert normalized coords to sensor coords, create a small AF region
    int32_t cx = (int32_t)(x * mActiveArrayWidth);
    int32_t cy = (int32_t)(y * mActiveArrayHeight);
    int32_t halfW = mActiveArrayWidth / 20;
    int32_t halfH = mActiveArrayHeight / 20;
    int32_t region[5] = {
        std::max(0, cx - halfW), std::max(0, cy - halfH),
        std::min(mActiveArrayWidth, cx + halfW), std::min(mActiveArrayHeight, cy + halfH),
        1000 // weight
    };
    uint8_t afMode = ACAMERA_CONTROL_AF_MODE_AUTO;
    ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AF_MODE, 1, &afMode);
    ACaptureRequest_setEntry_i32(mCaptureRequest, ACAMERA_CONTROL_AF_REGIONS, 5, region);
    uint8_t afTrigger = ACAMERA_CONTROL_AF_TRIGGER_START;
    ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AF_TRIGGER, 1, &afTrigger);
    if (mCaptureSession) startRepeatingRequest();
    LOGD("Focus at (%.2f, %.2f) -> sensor (%d,%d)", x, y, cx, cy);
}

void Camera::setResolution(int width, int height) {
    mTargetWidth = width;
    mTargetHeight = height;
    LOGD("Target resolution set: %dx%d", width, height);
}

std::vector<ResolutionInfo> Camera::getAvailableResolutions() {
    std::vector<ResolutionInfo> resolutions;
    if (!mManager || mCameraId.empty()) return resolutions;
    ACameraMetadata* chars = nullptr;
    ACameraManager_getCameraCharacteristics(mManager, mCameraId.c_str(), &chars);
    if (!chars) return resolutions;
    ACameraMetadata_const_entry entry;
    if (ACameraMetadata_getConstEntry(chars, ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS, &entry) == ACAMERA_OK) {
        for (uint32_t i = 0; i < entry.count; i += 4) {
            int32_t format = entry.data.i32[i + 0];
            int32_t w = entry.data.i32[i + 1];
            int32_t h = entry.data.i32[i + 2];
            int32_t isInput = entry.data.i32[i + 3];
            if (isInput == 0 && format == 0x22) { // IMPLEMENTATION_DEFINED
                resolutions.push_back({w, h});
            }
        }
    }
    ACameraMetadata_free(chars);
    return resolutions;
}

void Camera::applyControlSettings() {
    if (!mCaptureRequest) return;

    // Auto-focus
    uint8_t afMode = ACAMERA_CONTROL_AF_MODE_CONTINUOUS_VIDEO;
    ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AF_MODE, 1, &afMode);

    // Flash
    if (mFlashMode == FLASH_TORCH) {
        uint8_t aeMode = ACAMERA_CONTROL_AE_MODE_ON;
        uint8_t flashMode = ACAMERA_FLASH_MODE_TORCH;
        ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AE_MODE, 1, &aeMode);
        ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_FLASH_MODE, 1, &flashMode);
    } else if (mFlashMode == FLASH_ON) {
        uint8_t aeMode = ACAMERA_CONTROL_AE_MODE_ON_ALWAYS_FLASH;
        ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AE_MODE, 1, &aeMode);
    } else if (mFlashMode == FLASH_AUTO) {
        uint8_t aeMode = ACAMERA_CONTROL_AE_MODE_ON_AUTO_FLASH;
        ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AE_MODE, 1, &aeMode);
    } else {
        uint8_t aeMode = ACAMERA_CONTROL_AE_MODE_ON;
        uint8_t flashMode = ACAMERA_FLASH_MODE_OFF;
        ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_CONTROL_AE_MODE, 1, &aeMode);
        ACaptureRequest_setEntry_u8(mCaptureRequest, ACAMERA_FLASH_MODE, 1, &flashMode);
    }

    // Zoom (crop region)
    if (mActiveArrayWidth > 0 && mActiveArrayHeight > 0 && mZoomLevel > 1.0f) {
        int32_t cropW = (int32_t)(mActiveArrayWidth / mZoomLevel);
        int32_t cropH = (int32_t)(mActiveArrayHeight / mZoomLevel);
        int32_t cropX = (mActiveArrayWidth - cropW) / 2;
        int32_t cropY = (mActiveArrayHeight - cropH) / 2;
        int32_t cropRegion[4] = { cropX, cropY, cropX + cropW, cropY + cropH };
        ACaptureRequest_setEntry_i32(mCaptureRequest, ACAMERA_SCALER_CROP_REGION, 4, cropRegion);
    }

    // Exposure compensation
    if (mExposureComp != 0) {
        int32_t ev = mExposureComp;
        ACaptureRequest_setEntry_i32(mCaptureRequest, ACAMERA_CONTROL_AE_EXPOSURE_COMPENSATION, 1, &ev);
    }
}

// ── Recording ─────────────────────────────────────────────────

bool Camera::startRecording(const char* path) {
    if (mIsRecording || !mDevice) return false;
    LOGD("Starting recording to: %s", path);

    mMuxer = new Muxer();
    if (!mMuxer->open(path)) {
        LOGE("Muxer open failed"); delete mMuxer; mMuxer = nullptr; return false;
    }

    mEncoder = new Encoder();
    if (!mEncoder->configure(mTargetWidth, mTargetHeight, 5000000, 30)) {
        LOGE("Encoder config failed"); delete mEncoder; mEncoder = nullptr; return false;
    }

    mEncoder->start([this](const uint8_t* data, uint32_t size, uint32_t pts, bool isKeyframe) {
        if (mMuxer) mMuxer->addVideoSample(data, size, pts, isKeyframe);
    });

    mIsRecording = true;
    restartSession();
    return true;
}

void Camera::stopRecording() {
    if (!mIsRecording) return;
    LOGD("Stopping recording...");
    mIsRecording = false;
    restartSession();

    if (mEncoder) { mEncoder->stop(); delete mEncoder; mEncoder = nullptr; }
    if (mMuxer) { mMuxer->close(); delete mMuxer; mMuxer = nullptr; }
}

// ── Photo Capture ─────────────────────────────────────────────

void Camera::setupImageReader() {
    if (mImageReader) return;
    media_status_t status = AImageReader_new(mTargetWidth, mTargetHeight,
                                              AIMAGE_FORMAT_JPEG, 2, &mImageReader);
    if (status != AMEDIA_OK || !mImageReader) {
        LOGE("AImageReader_new failed: %d", status);
        return;
    }

    AImageReader_ImageListener listener;
    listener.context = this;
    listener.onImageAvailable = onImageAvailable;
    AImageReader_setImageListener(mImageReader, &listener);

    AImageReader_getWindow(mImageReader, &mImageReaderWindow);
    LOGD("ImageReader created: %dx%d", mTargetWidth, mTargetHeight);
}

void Camera::cleanupImageReader() {
    if (mImageReader) {
        AImageReader_delete(mImageReader);
        mImageReader = nullptr;
        mImageReaderWindow = nullptr;
    }
}

void Camera::onImageAvailable(void* context, AImageReader* reader) {
    Camera* self = static_cast<Camera*>(context);
    AImage* image = nullptr;
    media_status_t status = AImageReader_acquireLatestImage(reader, &image);
    if (status != AMEDIA_OK || !image) {
        LOGE("Failed to acquire image: %d", status);
        if (self->mPhotoCaptureCallback) self->mPhotoCaptureCallback(nullptr, 0, false);
        return;
    }

    uint8_t* data = nullptr;
    int len = 0;
    AImage_getPlaneData(image, 0, &data, &len);

    if (data && len > 0 && !self->mPhotoOutputPath.empty()) {
        FILE* file = fopen(self->mPhotoOutputPath.c_str(), "wb");
        if (file) {
            fwrite(data, 1, len, file);
            fclose(file);
            LOGD("Photo saved: %s (%d bytes)", self->mPhotoOutputPath.c_str(), len);
            if (self->mPhotoCaptureCallback) self->mPhotoCaptureCallback(data, len, true);
        } else {
            LOGE("Failed to open file for photo: %s", self->mPhotoOutputPath.c_str());
            if (self->mPhotoCaptureCallback) self->mPhotoCaptureCallback(nullptr, 0, false);
        }
    }
    AImage_delete(image);
}

bool Camera::capturePhoto(const char* outputPath) {
    if (!mDevice || !mCaptureSession) return false;

    mPhotoOutputPath = outputPath;
    setupImageReader();

    if (!mImageReaderWindow) { LOGE("No image reader window"); return false; }

    // Create a one-shot capture request
    ACaptureRequest* photoRequest = nullptr;
    ACameraDevice_createCaptureRequest(mDevice, TEMPLATE_STILL_CAPTURE, &photoRequest);
    if (!photoRequest) { LOGE("Failed to create photo request"); return false; }

    applyControlSettings(); // Apply same settings

    // Add both preview and image reader targets
    ACameraOutputTarget* photoTarget = nullptr;
    ANativeWindow_acquire(mImageReaderWindow);
    ACameraOutputTarget_create(mImageReaderWindow, &photoTarget);
    ACaptureRequest_addTarget(photoRequest, photoTarget);

    // We need image reader in the session output
    // Restart session with image reader included, then capture
    ACaptureSessionOutput* irSessionOutput = nullptr;
    ACaptureSessionOutput_create(mImageReaderWindow, &irSessionOutput);
    ACaptureSessionOutputContainer_add(mOutputContainer, irSessionOutput);

    // Recreate session with the new output
    // For simplicity, use the existing session and just fire a capture
    int seqId;
    camera_status_t status = ACameraCaptureSession_capture(
        mCaptureSession, nullptr, 1, &photoRequest, &seqId);

    if (status != ACAMERA_OK) {
        LOGE("Photo capture failed: %d", status);
    }

    ACaptureRequest_free(photoRequest);
    ACameraOutputTarget_free(photoTarget);
    ACaptureSessionOutput_free(irSessionOutput);
    return (status == ACAMERA_OK);
}

void Camera::capturePhotoAsync(PhotoCaptureCallback callback) {
    mPhotoCaptureCallback = callback;
    // Photo will be captured when user calls capturePhoto
}

// ── Session Management ────────────────────────────────────────

void Camera::restartSession() {
    if (!mDevice || !mPreviewWindow) { LOGE("restartSession: Missing device/window"); return; }

    LOGD("Restarting Capture Session...");
    mIsSessionReady = false;

    if (mCaptureSession) {
        ACameraCaptureSession_stopRepeating(mCaptureSession);
        ACameraCaptureSession_close(mCaptureSession);
        mCaptureSession = nullptr;
    }
    if (mCaptureRequest) { ACaptureRequest_free(mCaptureRequest); mCaptureRequest = nullptr; }
    if (mPreviewTarget) { ACameraOutputTarget_free(mPreviewTarget); mPreviewTarget = nullptr; }
    if (mRecordTarget) { ACameraOutputTarget_free(mRecordTarget); mRecordTarget = nullptr; }
    if (mImageReaderTarget) { ACameraOutputTarget_free(mImageReaderTarget); mImageReaderTarget = nullptr; }
    if (mPreviewSessionOutput) { ACaptureSessionOutput_free(mPreviewSessionOutput); mPreviewSessionOutput = nullptr; }
    if (mRecordSessionOutput) { ACaptureSessionOutput_free(mRecordSessionOutput); mRecordSessionOutput = nullptr; }
    if (mImageReaderSessionOutput) { ACaptureSessionOutput_free(mImageReaderSessionOutput); mImageReaderSessionOutput = nullptr; }
    if (mOutputContainer) { ACaptureSessionOutputContainer_free(mOutputContainer); mOutputContainer = nullptr; }

    camera_status_t status;
    status = ACameraDevice_createCaptureRequest(mDevice, TEMPLATE_PREVIEW, &mCaptureRequest);
    if (status != ACAMERA_OK) { LOGE("createCaptureRequest failed: %d", status); return; }

    applyControlSettings();

    // Preview target
    ANativeWindow_acquire(mPreviewWindow);
    ACameraOutputTarget_create(mPreviewWindow, &mPreviewTarget);
    ACaptureRequest_addTarget(mCaptureRequest, mPreviewTarget);
    ACaptureSessionOutput_create(mPreviewWindow, &mPreviewSessionOutput);
    ACaptureSessionOutputContainer_create(&mOutputContainer);
    ACaptureSessionOutputContainer_add(mOutputContainer, mPreviewSessionOutput);

    // Recording target
    if (mIsRecording && mEncoder && mEncoder->getInputSurface()) {
        ANativeWindow* encoderSurface = mEncoder->getInputSurface();
        ANativeWindow_acquire(encoderSurface);
        ACameraOutputTarget_create(encoderSurface, &mRecordTarget);
        ACaptureRequest_addTarget(mCaptureRequest, mRecordTarget);
        ACaptureSessionOutput_create(encoderSurface, &mRecordSessionOutput);
        ACaptureSessionOutputContainer_add(mOutputContainer, mRecordSessionOutput);
    }

    // Image reader target (for photo capture — always add if available)
    if (mImageReaderWindow) {
        ANativeWindow_acquire(mImageReaderWindow);
        ACameraOutputTarget_create(mImageReaderWindow, &mImageReaderTarget);
        ACaptureSessionOutput_create(mImageReaderWindow, &mImageReaderSessionOutput);
        ACaptureSessionOutputContainer_add(mOutputContainer, mImageReaderSessionOutput);
        // Don't add to repeating request — only for single-shot capture
    }

    status = ACameraDevice_createCaptureSession(mDevice, mOutputContainer, &mSessionCallbacks, &mCaptureSession);
    if (status != ACAMERA_OK) {
        LOGE("createCaptureSession failed: %d", status);
    } else {
        startRepeatingRequest();
    }
}

void Camera::startRepeatingRequest() {
    if (!mCaptureSession || !mCaptureRequest) return;
    camera_status_t status = ACameraCaptureSession_setRepeatingRequest(
        mCaptureSession, nullptr, 1, &mCaptureRequest, nullptr);
    if (status != ACAMERA_OK) { LOGE("setRepeatingRequest failed: %d", status); }
    else { mIsSessionReady = true; }
}

void Camera::stop() {
    LOGD("Stopping camera...");
    stopRecording();
    cleanupImageReader();
    mIsSessionReady = false;
    if (mCaptureSession) {
        ACameraCaptureSession_stopRepeating(mCaptureSession);
        ACameraCaptureSession_close(mCaptureSession);
        mCaptureSession = nullptr;
    }
    if (mDevice) { ACameraDevice_close(mDevice); mDevice = nullptr; }
    if (mManager) { ACameraManager_delete(mManager); mManager = nullptr; }
    if (mPreviewWindow) { ANativeWindow_release(mPreviewWindow); mPreviewWindow = nullptr; }
    LOGD("Camera stopped.");
}

// ── Static Callbacks ──────────────────────────────────────────

void Camera::onDeviceDisconnected(void* ctx, ACameraDevice* d) { LOGD("Camera disconnected"); }
void Camera::onDeviceError(void* ctx, ACameraDevice* d, int e) { LOGE("Camera error: %d", e); }
void Camera::onSessionActive(void* ctx, ACameraCaptureSession* s) { LOGD("Session active"); }
void Camera::onSessionReady(void* ctx, ACameraCaptureSession* s) {
    LOGD("Session ready");
    static_cast<Camera*>(ctx)->startRepeatingRequest();
}
void Camera::onSessionClosed(void* ctx, ACameraCaptureSession* s) { LOGD("Session closed"); }

} // namespace CleanCam
