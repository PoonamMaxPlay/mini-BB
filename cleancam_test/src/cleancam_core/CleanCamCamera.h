#ifndef CLEAN_CAM_CAMERA_H
#define CLEAN_CAM_CAMERA_H

#include <camera/NdkCameraManager.h>
#include <camera/NdkCameraDevice.h>
#include <camera/NdkCameraCaptureSession.h>
#include <media/NdkImageReader.h>
#include <android/native_window.h>
#include <string>
#include <vector>
#include <functional>

namespace CleanCam {

// Flash mode constants (match Android Camera2 API)
enum FlashMode {
    FLASH_OFF   = 0,
    FLASH_ON    = 1,
    FLASH_AUTO  = 2,
    FLASH_TORCH = 3
};

// Photo capture callback: called with JPEG data pointer, size, and success flag
typedef std::function<void(const uint8_t* data, uint32_t size, bool success)> PhotoCaptureCallback;

struct ResolutionInfo {
    int32_t width;
    int32_t height;
};

class Camera {
public:
    Camera();
    ~Camera();

    // Opens the camera (back or front based on current setting)
    bool open();
    
    // Starts the camera preview to a native surface
    bool startPreview(ANativeWindow* window);
    
    // Recording controls
    bool startRecording(const char* path);
    void stopRecording();

    // Stops the camera and releases all resources
    void stop();

    // Flips the camera between front and back
    void flip();

    // ── Phase 1: Camera Controls ──────────────────────────────

    // Flash control
    void setFlashMode(FlashMode mode);
    FlashMode getFlashMode() const { return mFlashMode; }

    // Zoom control (level: 1.0 = no zoom, up to maxZoom)
    void setZoom(float level);
    float getZoom() const { return mZoomLevel; }
    float getMaxZoom() const { return mMaxZoom; }

    // Exposure compensation (EV steps, typically -3 to +3)
    void setExposureCompensation(int ev);
    int getExposureCompensation() const { return mExposureComp; }

    // Tap-to-focus at normalized coordinates (0.0-1.0)
    void focusAt(float x, float y);

    // Resolution selection
    void setResolution(int width, int height);
    int getResolutionWidth() const { return mTargetWidth; }
    int getResolutionHeight() const { return mTargetHeight; }
    std::vector<ResolutionInfo> getAvailableResolutions();

    // Sensor orientation (degrees: 0, 90, 180, 270)
    int getSensorOrientation() const { return mSensorOrientation; }
    bool isFrontCamera() const { return mUseFrontCamera; }

    // ── Phase 3: Photo Capture ────────────────────────────────

    // Capture a still photo (JPEG) via AImageReader
    bool capturePhoto(const char* outputPath);

    // Async photo capture with callback
    void capturePhotoAsync(PhotoCaptureCallback callback);

private:
    void restartSession();
    void applyControlSettings();
    void queryCameraCapabilities();

    ACameraManager*                     mManager;
    ACameraDevice*                      mDevice;
    ACameraOutputTarget*                mPreviewTarget;
    ACameraOutputTarget*                mRecordTarget;
    ACameraOutputTarget*                mImageReaderTarget;
    
    ACaptureSessionOutput*              mPreviewSessionOutput;
    ACaptureSessionOutput*              mRecordSessionOutput;
    ACaptureSessionOutput*              mImageReaderSessionOutput;
    
    ACaptureSessionOutputContainer*     mOutputContainer;
    ACameraCaptureSession*              mCaptureSession;
    ACaptureRequest*                    mCaptureRequest;

    ANativeWindow*                      mPreviewWindow;
    bool                                mIsRecording;
    bool                                mIsSessionReady;
    bool                                mUseFrontCamera;

    class Encoder*                      mEncoder;
    class Muxer*                        mMuxer;

    std::string                         mCameraId;
    
    // ── Control state ─────────────────────────────────────────
    FlashMode   mFlashMode;
    float       mZoomLevel;
    float       mMaxZoom;
    int         mExposureComp;
    int         mTargetWidth;
    int         mTargetHeight;
    int         mSensorOrientation;

    // Sensor active array (needed for zoom crop region)
    int32_t     mActiveArrayWidth;
    int32_t     mActiveArrayHeight;

    // ── Photo capture ─────────────────────────────────────────
    AImageReader*       mImageReader;
    ANativeWindow*      mImageReaderWindow;
    PhotoCaptureCallback mPhotoCaptureCallback;
    std::string         mPhotoOutputPath;

    void setupImageReader();
    void cleanupImageReader();
    static void onImageAvailable(void* context, AImageReader* reader);

    // ── Callbacks ─────────────────────────────────────────────
    static void onDeviceDisconnected(void* context, ACameraDevice* device);
    static void onDeviceError(void* context, ACameraDevice* device, int error);
    
    static void onSessionActive(void* context, ACameraCaptureSession* session);
    static void onSessionReady(void* context, ACameraCaptureSession* session);
    static void onSessionClosed(void* context, ACameraCaptureSession* session);

    ACameraDevice_StateCallbacks            mDeviceCallbacks;
    ACameraCaptureSession_stateCallbacks    mSessionCallbacks;

    void startRepeatingRequest();
};

} // namespace CleanCam

#endif // CLEAN_CAM_CAMERA_H
