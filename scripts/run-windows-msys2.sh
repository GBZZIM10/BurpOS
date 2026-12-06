#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
exec ./build-windows/burpos_shell.exe
