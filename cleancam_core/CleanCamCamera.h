#ifndef CLEAN_CAM_CAMERA_H
#define CLEAN_CAM_CAMERA_H

#include <camera/NdkCameraManager.h>
#include <camera/NdkCameraDevice.h>
#include <camera/NdkCameraCaptureSession.h>
#include <media/NdkImageReader.h>
#include <string>

namespace CleanCam {

class Camera {
public:
    Camera();
    ~Camera();

    // Opens the default back camera
    bool open();
    
    // Starts the camera preview to a native surface
    bool startPreview(ANativeWindow* window);
    
    // Stops the camera
    void stop();

private:
    ACameraManager* mManager;
    ACameraDevice* mDevice;
    ACameraOutputTarget* mOutputTarget;
    ACaptureSessionOutput* mSessionOutput;
    ACaptureSessionOutputContainer* mOutputContainer;
    ACameraCaptureSession* mCaptureSession;
    ACaptureRequest* mCaptureRequest;

    std::string mCameraId;
    
    static void onDeviceDisconnected(void* context, ACameraDevice* device);
    static void onDeviceError(void* context, ACameraDevice* device, int error);
    
    ACameraDevice_StateCallbacks mDeviceCallbacks;
};

} // namespace CleanCam

#endif // CLEAN_CAM_CAMERA_H
