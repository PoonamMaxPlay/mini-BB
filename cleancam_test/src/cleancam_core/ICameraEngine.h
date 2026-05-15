#pragma once

#include <cstdint>
#include <string>

namespace CleanCam {

class ICameraEngine {
public:
    virtual ~ICameraEngine() = default;

    // Lifecycle
    virtual bool openCamera(int cameraId) = 0;
    virtual void closeCamera() = 0;

    // Preview
    virtual bool startPreview(void* nativeWindow) = 0; // ANativeWindow or equivalent
    virtual void stopPreview() = 0;

    // Recording
    virtual bool startRecording(const std::string& outputPath) = 0;
    virtual void stopRecording() = 0;

    // Photo capture
    virtual bool capturePhoto(const std::string& outputPath) = 0;

    // Controls
    virtual bool setResolution(int width, int height) = 0;
    virtual bool setFlashMode(int mode) = 0; // OFF, ON, TORCH, AUTO
    virtual bool setZoom(float level) = 0;
    virtual bool setExposure(int ev) = 0;
    virtual bool focusAt(float x, float y) = 0;

    // Query
    virtual bool getCurrentResolution(int& width, int& height) = 0;
    virtual float getMaxZoom() const = 0;
};

// Factory – will create Android or iOS implementation at runtime.
ICameraEngine* createCameraEngine();

} // namespace CleanCam
