#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

MODE="all"
WITH_PRESETS=1
WASM=0
OUTDIR="$ROOT/out"
OBJDIR="${TMPDIR:-/tmp}/laque-build-obj"
CXX="${CXX:-c++}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        static|lib) MODE="static" ;;
        shared|so|dylib) MODE="shared" ;;
        all) MODE="all" ;;
        --wasm|wasm) WASM=1; MODE="static" ;;
        --no-presets|nopresets) WITH_PRESETS=0 ;;
        --out) shift; OUTDIR="$1" ;;
        --clean|clean)
            rm -rf "$OBJDIR" "$OUTDIR"
            echo "CLEAN_OK"
            exit 0
            ;;
        -h|--help)
            echo "Usage: $0 [all|static|shared|clean] [--wasm] [--no-presets] [--out <dir>]"
            exit 0
            ;;
        *)
            echo "Unknown argument: $1" >&2
            exit 2
            ;;
    esac
    shift
done

if [[ "$WASM" -eq 1 ]]; then
    if [[ "$CXX" == "c++" ]]; then CXX="em++"; fi
    OS="Emscripten"
    SHARED_EXT="js"
    PLAT_DIRS="plat_null:src/platform/null plat_web:src/platform/web ren_webgl:src/render/webgl"
    EXCLUDE_REGEX=''
    LINK_FLAGS=()
    AR_BIN="emar"
else
    AR_BIN="ar"
    OS="$(uname -s)"
    if [[ "$OS" == "Darwin" ]]; then
        SHARED_EXT="dylib"
        PLAT_DIRS="plat_null:src/platform/null plat_mac:src/platform/macos ren_gl:src/render/gl ren_metal:src/render/metal"
        EXCLUDE_REGEX='src/render/gl/(linux|wayland|renderer|fx)\.cpp$'
        LINK_FLAGS=(-framework Cocoa -framework Metal -framework OpenGL -framework QuartzCore -ldl)
    elif [[ "$OS" == "Linux" ]]; then
        SHARED_EXT="so"
        PLAT_DIRS="plat_null:src/platform/null plat_linux:src/platform/linux ren_gl:src/render/gl"
        EXCLUDE_REGEX='src/render/gl/(macos|renderer|fx)\.cpp$'
        LINK_FLAGS=(-ldl -lpthread)
    else
        echo "Unsupported host OS: $OS (use build/build.bat on Windows or --wasm for Emscripten)" >&2
        exit 2
    fi
fi

DIRS=(
    "core:src/core"
    "layout:src/layout"
    "ui:src/ui"
    "text:src/text"
    "text_ttf:src/text/ttf"
    "ren_root:src/render"
    "ren_core:src/render/core"
    "ren_null:src/render/null"
)
if [[ "$WASM" -eq 0 ]]; then
    DIRS+=("ren_vk:src/render/vulkan")
fi
for entry in $PLAT_DIRS; do
    DIRS+=("$entry")
done
if [[ "$WITH_PRESETS" -eq 1 ]]; then
    DIRS+=("presets:src/presets")
fi

NJOBS="${LAQUE_JOBS:-}"
if [[ -z "$NJOBS" ]]; then
    if command -v nproc >/dev/null 2>&1; then
        NJOBS="$(nproc)"
    elif command -v sysctl >/dev/null 2>&1; then
        NJOBS="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
    else
        NJOBS=4
    fi
fi

rm -rf "$OBJDIR"
mkdir -p "$OBJDIR" "$OUTDIR"

BASE_FLAGS=(-std=c++20 -O2 -Wall -Wextra -Werror -I"$ROOT/include" -I"$ROOT/src")
if [[ "$WASM" -eq 0 ]]; then
    BASE_FLAGS+=(-fPIC)
fi

compile_batch() {
    local subbase="$1"
    shift
    local pairs=("$@")
    local pids=()
    local failed=0
    local i=0
    while [[ $i -lt ${#pairs[@]} ]]; do
        local src="${pairs[$i]}"
        local obj="${pairs[$((i+1))]}"
        i=$((i+2))
        "$CXX" "${BASE_FLAGS[@]}" ${EXTRA_FLAGS[@]+"${EXTRA_FLAGS[@]}"} -c "$src" -o "$obj" &
        pids+=($!)
        if [[ ${#pids[@]} -ge "$NJOBS" ]]; then
            for p in ${pids[@]+"${pids[@]}"}; do
                if ! wait "$p"; then failed=1; fi
            done
            pids=()
        fi
    done
    for p in ${pids[@]+"${pids[@]}"}; do
        if ! wait "$p"; then failed=1; fi
    done
    if [[ "$failed" -ne 0 ]]; then
        echo "COMPILE_FAILED ($subbase)" >&2
        exit 1
    fi
}

EXTRA_FLAGS=()
COMMON_OBJS=()
PAIRS=()
for entry in "${DIRS[@]}"; do
    key="${entry%%:*}"
    dir="${entry#*:}"
    subobj="$OBJDIR/obj/$key"
    mkdir -p "$subobj"
    shopt -s nullglob
    files=("$ROOT/$dir"/*.cpp)
    shopt -u nullglob
    for src in ${files[@]+"${files[@]}"}; do
        if [[ -n "$EXCLUDE_REGEX" && "$src" =~ $EXCLUDE_REGEX ]]; then
            continue
        fi
        base="$(basename "$src" .cpp)"
        obj="$subobj/$base.o"
        PAIRS+=("$src" "$obj")
        COMMON_OBJS+=("$obj")
    done
done

compile_batch "common" "${PAIRS[@]}"

CAPI_FILES=()
if [[ "$WITH_PRESETS" -eq 1 ]]; then
    shopt -s nullglob
    CAPI_FILES=("$ROOT/src/capi"/*.cpp)
    shopt -u nullglob
fi

if [[ "$MODE" == "static" || "$MODE" == "all" ]]; then
    LIB_OBJS=("${COMMON_OBJS[@]}")
    if [[ "$WITH_PRESETS" -eq 1 && ${#CAPI_FILES[@]} -gt 0 ]]; then
        mkdir -p "$OBJDIR/capi_static"
        EXTRA_FLAGS=()
        CAPI_PAIRS=()
        for src in "${CAPI_FILES[@]}"; do
            base="$(basename "$src" .cpp)"
            obj="$OBJDIR/capi_static/$base.o"
            CAPI_PAIRS+=("$src" "$obj")
            LIB_OBJS+=("$obj")
        done
        compile_batch "capi_static" "${CAPI_PAIRS[@]}"
    fi
    out="$OUTDIR/liblaque.a"
    rm -f "$out"
    "$AR_BIN" rcs "$out" "${LIB_OBJS[@]}"
    echo "STATIC_OK -> $out"
fi

if [[ "$MODE" == "shared" || "$MODE" == "all" ]]; then
    SH_OBJS=("${COMMON_OBJS[@]}")
    if [[ "$WITH_PRESETS" -eq 1 && ${#CAPI_FILES[@]} -gt 0 ]]; then
        mkdir -p "$OBJDIR/capi_shared"
        EXTRA_FLAGS=(-DLAQUE_BUILD_SHARED)
        CAPI_PAIRS=()
        for src in "${CAPI_FILES[@]}"; do
            base="$(basename "$src" .cpp)"
            obj="$OBJDIR/capi_shared/$base.o"
            CAPI_PAIRS+=("$src" "$obj")
            SH_OBJS+=("$obj")
        done
        compile_batch "capi_shared" "${CAPI_PAIRS[@]}"
    fi
    out="$OUTDIR/liblaque.$SHARED_EXT"
    if [[ "$OS" == "Darwin" ]]; then
        "$CXX" -dynamiclib -o "$out" "${SH_OBJS[@]}" ${LINK_FLAGS[@]+"${LINK_FLAGS[@]}"}
    else
        "$CXX" -shared -o "$out" "${SH_OBJS[@]}" ${LINK_FLAGS[@]+"${LINK_FLAGS[@]}"}
    fi
    echo "SHARED_OK -> $out"
fi

echo "BUILD_OK ($MODE, $OS) -> $OUTDIR"
