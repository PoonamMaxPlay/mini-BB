#pragma once

#include "ICameraEngine.h"
#include "CleanCamCamera.h"

namespace CleanCam {

class CameraEngineAndroid : public ICameraEngine {
public:
    CameraEngineAndroid();
    ~CameraEngineAndroid() override;

    // ICameraEngine overrides
    bool openCamera(int cameraId) override;
    void closeCamera() override;
    bool startPreview(void* nativeWindow) override;
    void stopPreview() override;
    bool startRecording(const std::string& outputPath) override;
    void stopRecording() override;
    bool capturePhoto(const std::string& outputPath) override;
    bool setResolution(int width, int height) override;
    bool setFlashMode(int mode) override;
    bool setZoom(float level) override;
    bool setExposure(int ev) override;
    bool focusAt(float x, float y) override;
    bool getCurrentResolution(int& width, int& height) override;
    float getMaxZoom() const override;
    
    // Android-specific access for legacy Session/JNI support
    Camera* getCamera() const { return mCamera; }

private:
    Camera* mCamera; // Reuse existing CleanCam::Camera implementation
};

} // namespace CleanCam
