#!/usr/bin/env bash
# BurpOS - build para Windows (MSYS2 UCRT64) e FreeBSD (cross-compile).
# Uso: ./build.sh [windows|freebsd|all] [--no-run] [--no-editor]
#   --no-editor  compila SEM o Editor XML de desenvolvedor (-DBURPOS_ENABLE_EDITOR=OFF)
# Rode no terminal "MSYS2 UCRT64".
set -euo pipefail

SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT_DIR="$SRC_DIR/dist"
ROOT="${BURPOS_WORK:-/c/burpos-build}"
WORK="$ROOT/run-$(date +%Y%m%d-%H%M%S)"   # pasta nova a cada execucao (evita arquivos presos)
LSRC="$WORK/src"
JOBS="$(nproc)"
P="mingw-w64-ucrt-x86_64"
TARGET="windows"; RUN=1; EDITOR_FLAG="ON"
for a in "$@"; do
    case "$a" in
        windows|freebsd|all) TARGET="$a" ;;
        --no-run) RUN=0 ;;
        --no-editor) EDITOR_FLAG="OFF" ;;
        *) echo "Uso: $0 [windows|freebsd|all] [--no-run] [--no-editor]"; exit 1 ;;
    esac
done
FREEBSD_SYSROOT="${FREEBSD_SYSROOT:-/c/freebsd-sysroot}"
FREEBSD_TRIPLE="${FREEBSD_TRIPLE:-x86_64-unknown-freebsd14.1}"
mkdir -p "$WORK"

check_env() {
    [[ "${MSYSTEM:-}" == "UCRT64" ]] || { echo "ERRO: abra o terminal MSYS2 UCRT64."; exit 1; }
    [[ "$(command -v cmake)" == /ucrt64/bin/cmake ]] || { echo "ERRO: cmake errado no PATH (use o do UCRT64)."; exit 1; }
}
kill_stale() { taskkill //F //IM cmake.exe //IM ninja.exe //IM cc1plus.exe //IM burpos_shell.exe >/dev/null 2>&1 || true; }
clean_old() { for d in "$ROOT"/run-*; do [[ "$d" != "$WORK" ]] && rm -rf "$d" 2>/dev/null || true; done; }

# Copia o codigo para disco local com timestamps atuais (evita o loop "Re-running CMake" em G:).
sync_source() {
    echo ">> Copiando codigo para disco local..."
    mkdir -p "$LSRC"
    tar -C "$SRC_DIR" --exclude=./build --exclude=./dist --exclude=./.git -cf - . | tar -C "$LSRC" -xmf -
    find "$LSRC" -exec touch {} + 2>/dev/null || true
    sleep 1
}
copy_resources() {
    for d in layouts assets apps store media; do [[ -d "$LSRC/$d" ]] && cp -r "$LSRC/$d" "$1/"; done
    [[ -f "$LSRC/README-PORTABILITY.md" ]] && cp "$LSRC/README-PORTABILITY.md" "$1/"
    return 0
}
publish() { rm -rf "$OUT_DIR/$1" 2>/dev/null || true; mkdir -p "$OUT_DIR"; cp -r "$2" "$OUT_DIR/$1"; }

build_windows() {
    check_env
    pacman -S --needed --noconfirm $P-toolchain $P-cmake $P-ninja $P-pkgconf \
        $P-SDL2 $P-SDL2_ttf $P-SDL2_image $P-SDL2_mixer $P-curl $P-sqlite3 $P-tinyxml2 $P-argon2 >/dev/null 2>&1 || true
    sync_source
    local B="$WORK/windows/build" D="$WORK/windows/dist"; mkdir -p "$B" "$D"
    echo ">> Configurando (uma vez)..."
    cmake -S "$LSRC" -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DBURPOS_ENABLE_EDITOR=$EDITOR_FLAG 2>&1 | grep -v "Source files:"
    echo ">> Compilando..."
    cmake --build "$B" -j "$JOBS"
    cp "$B/burpos_shell.exe" "$D/"
    ldd "$D/burpos_shell.exe" | awk '/\/ucrt64\//{print $3}' | sort -u | while read -r dll; do cp -n "$dll" "$D/"; done
    copy_resources "$D"; publish windows "$D"
    echo ">> OK: $OUT_DIR/windows/burpos_shell.exe"
    if [[ $RUN -eq 1 ]]; then cd "$OUT_DIR/windows" && ./burpos_shell.exe; fi
}

build_freebsd() {
    check_env
    [[ -d "$FREEBSD_SYSROOT/usr" ]] || { echo "ERRO: sysroot FreeBSD nao encontrado em $FREEBSD_SYSROOT"; return 1; }
    pacman -S --needed --noconfirm $P-clang $P-lld $P-cmake $P-ninja >/dev/null 2>&1 || true
    sync_source
    local B="$WORK/freebsd/build" D="$WORK/freebsd/dist" TC="$WORK/freebsd/toolchain.cmake"; mkdir -p "$B" "$D"
    cat > "$TC" <<TCEOF
set(CMAKE_SYSTEM_NAME FreeBSD)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_SYSROOT "$FREEBSD_SYSROOT")
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET $FREEBSD_TRIPLE)
set(CMAKE_CXX_COMPILER_TARGET $FREEBSD_TRIPLE)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_FIND_ROOT_PATH "$FREEBSD_SYSROOT" "$FREEBSD_SYSROOT/usr/local")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
TCEOF
    cmake -S "$LSRC" -B "$B" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release \
          -DBURPOS_ENABLE_EDITOR=$EDITOR_FLAG 2>&1 | grep -v "Source files:"
    cmake --build "$B" -j "$JOBS"
    cp "$B/burpos_shell" "$B/burpos-admin-helper" "$D/"
    copy_resources "$D"; publish freebsd "$D"
    echo ">> OK: $OUT_DIR/freebsd (ELF FreeBSD; nao roda no Windows)"
}

kill_stale; clean_old
case "$TARGET" in
    windows) build_windows ;;
    freebsd) RUN=0; build_freebsd ;;
    all)     build_freebsd || echo "(FreeBSD ignorado)"; build_windows ;;
esac
