#!/bin/sh
set -eu
BUILD_DIR="${1:-build}"
OUT_DIR="${2:-dist}"
ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
STAGE="$ROOT/.ota-stage-freebsd"
mkdir -p "$ROOT/$OUT_DIR"
rm -rf "$STAGE"
mkdir -p "$STAGE"
cmake --install "$ROOT/$BUILD_DIR" --prefix "$STAGE"
tar -czf "$ROOT/$OUT_DIR/burpos-stable-freebsd-x64.tar.gz" -C "$STAGE" .
echo "Release asset criado em $ROOT/$OUT_DIR/burpos-stable-freebsd-x64.tar.gz"
echo 'Publique em uma GitHub Release Stable. O GitHub deve exibir digest sha256 para o asset.'
