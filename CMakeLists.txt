cmake_minimum_required(VERSION 3.16)
project(FLVideoMode LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "VideoMode.dll must be built as 32-bit (x86 / Win32) for Vanilla Freelancer.")
endif()

add_library(VideoMode SHARED
    src/dllmain.cpp
    src/config.cpp
    src/soundtrack.cpp
    src/fl_hooks.cpp
    src/video_mode.cpp
    src/camera_path.cpp
    src/free_camera.cpp
    src/path_store.cpp
    src/overlay_ui.cpp
    src/screenshot.cpp
    src/obs_protocol.cpp
    src/obs_client.cpp
)

set_target_properties(VideoMode PROPERTIES
    PREFIX ""
    OUTPUT_NAME "VideoMode"
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)

target_compile_definitions(VideoMode PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(VideoMode PRIVATE user32 gdi32 shell32 ws2_32)

if(MSVC)
    target_compile_options(VideoMode PRIVATE /W4 /O2 /MT)
else()
    target_compile_options(VideoMode PRIVATE -Wall -Wextra -O2)
    target_link_options(VideoMode PRIVATE -static -static-libgcc -static-libstdc++ -s)
endif()
