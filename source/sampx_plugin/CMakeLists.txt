cmake_minimum_required(VERSION 3.19)
project(sampx_http VERSION 1.0 LANGUAGES CXX)
# -----------------------------------------------------------------------
# Plugin server SAMPX (varian sampx asli, bukan presmod_http):
#   - HTTP asset server TCP di port game, folder dari plugins/sampx_http.cfg
#   - RPC "/sx" TIDAK di-hook di sini (ditangani pawnraknet + sampx.inc)
# Harus 32-bit (samp-server / omp-server adalah x86).
# -----------------------------------------------------------------------
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "sampx_http must be built as 32-bit.\n"
        "  Windows : cmake -A Win32 ...\n"
        "  Linux   : add -DCMAKE_CXX_FLAGS=-m32 to cmake invocation")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()
add_library(sampx_http SHARED sampx_http.cpp)
set_target_properties(sampx_http PROPERTIES
    PREFIX      ""
    OUTPUT_NAME "sampx_http"
)
target_compile_definitions(sampx_http PRIVATE
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
    _WINSOCK_DEPRECATED_NO_WARNINGS
)
if(MSVC)
    target_compile_options(sampx_http PRIVATE
        /W3 /WX-
        /MP
        /wd4100
        /wd4996
    )
    target_link_libraries(sampx_http PRIVATE ws2_32)
    set_target_properties(sampx_http PROPERTIES
        LINK_FLAGS "/DEF:\"${CMAKE_CURRENT_SOURCE_DIR}/sampx_http.def\""
    )
else()
    target_compile_options(sampx_http PRIVATE
        -Wall -Wextra
        -Wno-unused-parameter
        -fvisibility=hidden
    )
    target_link_options(sampx_http PRIVATE
        -static-libstdc++
        -static-libgcc
    )
    target_link_libraries(sampx_http PRIVATE pthread)
endif()
install(TARGETS sampx_http
    RUNTIME DESTINATION .
    LIBRARY DESTINATION .
)
