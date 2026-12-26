#!/bin/sh
# Build presmod_http.so (32-bit) on Linux
# Requires: g++ with multilib support (apt install g++-multilib)
set -e
cd "$(dirname "$0")"

g++ -m32 -O2 -std=c++17 \
    -fPIC -shared \
    -fvisibility=hidden \
    -static-libstdc++ -static-libgcc \
    -Wall -Wextra -Wno-unused-parameter \
    -o presmod_http.so sampx_http.cpp \
    -lpthread

echo "[presmod_http] OK: presmod_http.so"
