#!/bin/sh
# Build sampx_http.so (32-bit) on Linux — plain SA-MP plugin variant.
# Requires: g++ with multilib support (apt install g++-multilib)
set -e
cd "$(dirname "$0")"
g++ -m32 -O2 -std=c++17 -fPIC -shared -fvisibility=hidden -static-libstdc++ -static-libgcc \
    -o sampx_http.so sampx_http.cpp -lpthread
echo "[sampx_http] OK: sampx_http.so"
