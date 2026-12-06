#!/usr/bin/env bash
set -euo pipefail
# Run from an MSYS2 UCRT64 shell.
cmake -S . -B build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++
cmake --build build-windows --parallel
