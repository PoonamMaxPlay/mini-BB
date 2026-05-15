cmake_minimum_required(VERSION 3.10)
project(CleanCam)

set(CMAKE_CXX_STANDARD 11)

include_directories(.)

add_executable(cleancam_demo 
    main.cpp 
    cleancam_core/CleanCamMuxer.cpp
    cleancam_core/CleanCamParser.cpp
)
