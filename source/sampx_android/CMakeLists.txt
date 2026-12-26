cmake_minimum_required(VERSION 3.20)
project(presmod_android LANGUAGES CXX)

# Android NDK toolchain required
if(NOT ANDROID)
    message(FATAL_ERROR "Build with the Android NDK toolchain file.\n"
        "Example:\n"
        "  cmake -S . -B build -G Ninja\n"
        "    -DCMAKE_TOOLCHAIN_FILE=<ndk>/build/cmake/android.toolchain.cmake\n"
        "    -DANDROID_ABI=armeabi-v7a\n"
        "    -DANDROID_PLATFORM=android-21\n"
        "    -DAML_DIR=<androidmodloader>")
endif()

# AML (AndroidModLoader) checkout required
if(NOT DEFINED AML_DIR)
    set(AML_DIR "$ENV{AML_DIR}")
endif()
if(NOT EXISTS "${AML_DIR}/mod/amlmod.h")
    message(FATAL_ERROR
        "Set AML_DIR to an AndroidModLoader checkout "
        "(the folder that contains mod/amlmod.h).\n"
        "  cmake ... -DAML_DIR=/path/to/androidmodloader")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PRESMOD_SOURCES
    src/main.cpp
    src/aml.cpp
    src/util.cpp
    src/gta.cpp
    src/samp_bridge.cpp
    src/protocol.cpp
    src/downloader.cpp
    src/models.cpp
    src/timecyc.cpp
    src/effects.cpp
)

# Include optional AML helper sources if present
foreach(extra mod/config.cpp mod/logger.cpp)
    if(EXISTS "${AML_DIR}/${extra}")
        list(APPEND PRESMOD_SOURCES "${AML_DIR}/${extra}")
    endif()
endforeach()

add_library(presmod_android SHARED ${PRESMOD_SOURCES})

set_target_properties(presmod_android PROPERTIES
    OUTPUT_NAME "presmod_android"   # produces libpresmod_android.so
)

target_include_directories(presmod_android PRIVATE
    src
    "${AML_DIR}"
)

target_compile_options(presmod_android PRIVATE
    -O2
    -fexceptions
    -frtti
    -Wall
    -Wno-unused-function
)

target_link_libraries(presmod_android PRIVATE log dl)
