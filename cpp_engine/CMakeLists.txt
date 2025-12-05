cmake_minimum_required(VERSION 3.10)
project(NDIRecorder)

# Use C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# --- PATHS ---
set(NDI_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/ndi_sdk")
# CRITICAL: This matches the exact file in your vendor folder
set(NDI_LIB_PATH "${NDI_SDK_DIR}/lib/x86_64-linux-gnu/libndi.so.6.2.1")

# --- INCLUDES ---
include_directories(include)
include_directories(${NDI_SDK_DIR}/include)

# --- DEPENDENCIES ---
find_package(PkgConfig REQUIRED)
pkg_check_modules(AVCODEC REQUIRED libavcodec)
pkg_check_modules(AVFORMAT REQUIRED libavformat)
pkg_check_modules(AVUTIL REQUIRED libavutil)
pkg_check_modules(SWSCALE REQUIRED libswscale)
pkg_check_modules(SWRESAMPLE REQUIRED libswresample)

# JSON Library
find_package(nlohmann_json REQUIRED)

# NEW: Structured Logging Library
find_package(spdlog REQUIRED)

# --- SOURCES ---
# Automatically find all .cpp files in src/ (including Logger.cpp)
file(GLOB_RECURSE SOURCES "src/*.cpp")

# --- EXECUTABLE ---
add_executable(ndi_engine ${SOURCES})

# --- LINKING (All Dependencies) ---
target_link_libraries(ndi_engine PRIVATE 
    ${NDI_LIB_PATH}
    ${AVCODEC_LIBRARIES} 
    ${AVFORMAT_LIBRARIES} 
    ${AVUTIL_LIBRARIES} 
    ${SWSCALE_LIBRARIES}
    ${SWRESAMPLE_LIBRARIES}
    nlohmann_json::nlohmann_json
    spdlog::spdlog             # <--- FINAL LINK FOR LOGGING
    pthread 
    dl
)