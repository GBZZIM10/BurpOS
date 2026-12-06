#!/bin/sh
set -eu
# Run on FreeBSD with the native Clang toolchain.
cmake -S . -B build-freebsd -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++
cmake --build build-freebsd --parallel "$(sysctl -n hw.ncpu)"
