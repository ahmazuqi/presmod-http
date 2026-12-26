cmake_minimum_required(VERSION 3.19)
project(presmod_http VERSION 1.2 LANGUAGES CXX)

# -----------------------------------------------------------------------
# Must be 32-bit (SA-MP server is x86)
# -----------------------------------------------------------------------
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "presmod_http must be built as 32-bit.\n"
        "  Windows : cmake -A Win32 ...\n"
        "  Linux   : add -DCMAKE_CXX_FLAGS=-m32 to cmake invocation")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

# -----------------------------------------------------------------------
# Fetch open.mp SDK + Pawn compiler source (menyediakan amx/amx.h)
# -----------------------------------------------------------------------
include(FetchContent)

# open.mp SDK — ICore, INetwork, NetworkBitStream, NetworkInEventHandler
FetchContent_Declare(omp-sdk
    GIT_REPOSITORY https://github.com/openmultiplayer/open.mp-sdk.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
    GIT_SUBMODULES_RECURSE TRUE
)
FetchContent_MakeAvailable(omp-sdk)

# Pawn compiler source — menyediakan amx/amx.h yang dibutuhkan pawn.hpp
FetchContent_Declare(pawn-compiler
    GIT_REPOSITORY https://github.com/openmultiplayer/compiler.git
    GIT_TAG        master
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(pawn-compiler)

# -----------------------------------------------------------------------
# presmod_http target
# -----------------------------------------------------------------------
add_library(presmod_http SHARED sampx_http.cpp)

set_target_properties(presmod_http PROPERTIES
    PREFIX      ""
    OUTPUT_NAME "presmod_http"
)

# omp SDK + Pawn compiler source (amx.h) include paths
target_link_libraries(presmod_http PRIVATE OMP-SDK)
target_include_directories(presmod_http PRIVATE
    ${pawn-compiler_SOURCE_DIR}/source        # amx/amx.h
    ${pawn-compiler_SOURCE_DIR}/source/linux  # Linux-specific AMX headers
)
target_compile_definitions(presmod_http PRIVATE
    HAVE_STDINT_H=1
    PAWN_CELL_SIZE=32
)

target_compile_definitions(presmod_http PRIVATE
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    _WINSOCK_DEPRECATED_NO_WARNINGS
)

if(MSVC)
    target_compile_options(presmod_http PRIVATE
        /W3 /WX-
        /MP             # parallel compilation
        /wd4100         # unreferenced formal parameter
        /wd4996         # deprecated POSIX names
    )
    target_link_libraries(presmod_http PRIVATE ws2_32)
    # Export exactly the symbols in the .def file
    set_target_properties(presmod_http PROPERTIES
        LINK_FLAGS "/DEF:\"${CMAKE_CURRENT_SOURCE_DIR}/sampx_http.def\""
    )
else()
    target_compile_options(presmod_http PRIVATE
        -Wall -Wextra
        -Wno-unused-parameter
        -fvisibility=hidden
    )
    target_link_options(presmod_http PRIVATE
        -static-libstdc++
        -static-libgcc
    )
    target_link_libraries(presmod_http PRIVATE pthread)
endif()

# -----------------------------------------------------------------------
# Install
# -----------------------------------------------------------------------
install(TARGETS presmod_http
    RUNTIME DESTINATION .   # .dll on Windows
    LIBRARY DESTINATION .   # .so  on Linux
)
