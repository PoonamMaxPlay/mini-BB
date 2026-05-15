#ifndef CLEAN_CAM_ENCODER_H
#define CLEAN_CAM_ENCODER_H

#include <media/NdkMediaCodec.h>
#include <media/NdkMediaFormat.h>
#include <android/native_window.h>
#include <functional>
#include <thread>
#include <atomic>

namespace CleanCam {

typedef std::function<void(const uint8_t* data, uint32_t size, uint32_t pts, bool isKeyframe)> EncodedFrameCallback;

class Encoder {
public:
    Encoder();
    ~Encoder();

    bool configure(int width, int height, int bitrate, int fps);
    bool start(EncodedFrameCallback callback);
    void stop();

    ANativeWindow* getInputSurface() const { return mInputSurface; }

private:
    void encodingLoop();

    AMediaCodec* mCodec;
    ANativeWindow* mInputSurface;
    std::thread mThread;
    std::atomic<bool> mIsRunning;
    EncodedFrameCallback mCallback;

    int mWidth;
    int mHeight;
    int mFps;
};

} // namespace CleanCam

#endif // CLEAN_CAM_ENCODER_H
