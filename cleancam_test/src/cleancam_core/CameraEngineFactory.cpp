#include "ICameraEngine.h"
#include "CameraEngineAndroid.h"

namespace CleanCam {

ICameraEngine* createCameraEngine() {
    // For now we only have Android implementation.
    return new CameraEngineAndroid();
}

} // namespace CleanCam
