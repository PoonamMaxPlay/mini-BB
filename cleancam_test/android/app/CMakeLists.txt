cmake_minimum_required(VERSION 3.10)
project(CleanCam)

set(CMAKE_CXX_STANDARD 17)

add_library(cleancam SHARED
    ../../src/cleancam_core/CleanCamMuxer.cpp
    ../../src/cleancam_core/CleanCamParser.cpp
    ../../src/cleancam_core/CleanCamBridge.cpp
    ../../src/cleancam_core/CleanCamCamera.cpp
    ../../src/cleancam_core/CleanCamEncoder.cpp
    ../../src/cleancam_core/CleanCamRecordingSession.cpp
    ../../src/cleancam_core/CleanCamEditor.cpp
    ../../src/cleancam_core/CleanCamAudioRecorder.cpp
    ../../src/cleancam_core/CleanCamAudioEncoder.cpp
    ../../src/cleancam_core/CameraEngineAndroid.cpp
    ../../src/cleancam_core/CameraEngineFactory.cpp
)


target_link_libraries(cleancam
    log
    android
    camera2ndk
    mediandk
    aaudio
)
