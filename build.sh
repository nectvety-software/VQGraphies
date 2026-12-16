#!/usr/bin/env bash
# VQGraphies — build script (no make/cmake required, only gcc + ar).
#
#   ./build.sh lib       -> build/libvqg.a (library + VQE engine)
#   ./build.sh shot      -> build/shot (headless PNG renderer)
#   ./build.sh check     -> contrast + widget checks
#   ./build.sh gallery   -> renders out/*.png and the contact sheet
#   ./build.sh package   -> dist/vqgraphies-<ver>.tar.gz / .zip release tree
#   ./build.sh vqe       -> dist/vqe/*.vqe component packages (.vqe format 1)
#   ./build.sh clean
#
# On Windows/MSYS2: PATH must include the ucrt64 toolchain, e.g.
#   PATH=/c/msys64/ucrt64/bin:$PATH ./build.sh shot
#
# Set FORCE=1 to rebuild everything from scratch.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

# On MSYS2 the UCRT64 toolchain is not on PATH by default. Add it if gcc is
# missing so ./build.sh works from a plain shell.
if ! command -v gcc >/dev/null 2>&1; then
    for d in /c/msys64/ucrt64/bin /c/msys64/mingw64/bin; do
        if [ -x "$d/gcc.exe" ]; then
            export PATH="$d:$PATH"
            break
        fi
    done
fi

CC="${CC:-gcc}"
AR="${AR:-ar}"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

BUILD="build"
OUT="out"

CFLAGS=(-std=c99 -O2 -g -Iinclude -Iengine -I. -w)

mkdir -p "$BUILD/vqg" "$OUT"

# --- job pool ---------------------------------------------------------------
compile() {
    local src="$1" obj="$2"
    mkdir -p "$(dirname "$obj")"
    "$CC" "${CFLAGS[@]}" -c "$src" -o "$obj"
}

compile_all() {
    local running=0
    while (($#)); do
        local src="$1" obj="$2"
        shift 2
        compile "$src" "$obj" &
        running=$((running + 1))
        if ((running >= JOBS)); then
            wait -n || { echo "compile failed: $src" >&2; exit 1; }
            running=$((running - 1))
        fi
    done
    wait
}

# --- targets ----------------------------------------------------------------
# The library and the engine are one archive now.
build_vqg() {
    echo "compiling VQGraphies + VQE..."
    local calls=()
    for src in src/*.c engine/vqe.c engine/vqe_draw.c engine/vqe_font.c \
               engine/vqe_display.c engine/vqe_path.c; do
        calls+=("$src" "$BUILD/vqg/$(basename "${src%.c}").o")
    done
    compile_all "${calls[@]}"
    "$AR" rcs "$BUILD/libvqg.a" $(find "$BUILD/vqg" -name '*.o')
    echo "built $BUILD/libvqg.a"
}

build_shot() {
    build_vqg
    echo "linking shot..."
    "$CC" "${CFLAGS[@]}" tools/shot.c tools/png_write.c -o "$BUILD/shot" \
        "$BUILD/libvqg.a" -lz -lm
    echo "built $BUILD/shot"
}

build_fileapp() {
    build_vqg
    echo "linking fileapp..."
    "$CC" "${CFLAGS[@]}" tools/fileapp.c tools/png_write.c -o "$BUILD/fileapp" \
        "$BUILD/libvqg.a" -lz -lm
    echo "built $BUILD/fileapp"
}

build_contrast() {
    build_vqg
    echo "linking contrast..."
    "$CC" "${CFLAGS[@]}" tools/contrast.c -o "$BUILD/contrast" \
        "$BUILD/libvqg.a" -lm
    echo "built $BUILD/contrast"
}

build_widgets() {
    build_vqg
    echo "linking widgets..."
    "$CC" "${CFLAGS[@]}" tools/widgets.c -o "$BUILD/widgets" \
        "$BUILD/libvqg.a" -lm
    echo "built $BUILD/widgets"
}

build_rust() {
    echo "building Rust wrapper..."
    (cd rust/qeaf && cargo run --quiet --example showcase) || return 1
    python tools/ppm_to_png.py out/qeaf-rust.ppm out/qeaf-rust.png
    rm -f out/qeaf-rust.ppm
}

build_rust_test() {
    echo "testing Rust wrapper..."
    (cd rust/qeaf && cargo test --quiet)
}

build_qeaf() {
    build_vqg
    echo "linking qeaf showcase..."
    "$CC" "${CFLAGS[@]}" tools/qeaf_showcase.c tools/png_write.c \
        -o "$BUILD/qeaf_showcase" "$BUILD/libvqg.a" -lz -lm
    echo "built $BUILD/qeaf_showcase"
}

build_qeaf_check() {
    build_vqg
    echo "linking qeaf check..."
    "$CC" "${CFLAGS[@]}" tools/qeaf_check.c -o "$BUILD/qeaf_check" \
        "$BUILD/libvqg.a" -lm
    echo "built $BUILD/qeaf_check"
}

build_amber() {
    build_vqg
    echo "linking amber showcase..."
    "$CC" "${CFLAGS[@]}" tools/amber_showcase.c tools/png_write.c \
        -o "$BUILD/amber_showcase" "$BUILD/libvqg.a" -lz -lm
    echo "built $BUILD/amber_showcase"
}

build_amber_check() {
    build_vqg
    echo "linking amber check..."
    "$CC" "${CFLAGS[@]}" tools/amber_check.c -o "$BUILD/amber_check" \
        "$BUILD/libvqg.a" -lm
    echo "built $BUILD/amber_check"
}

build_smooth() {
    build_vqg
    echo "linking smooth..."
    "$CC" "${CFLAGS[@]}" tools/smooth.c -o "$BUILD/smooth" \
        "$BUILD/libvqg.a" -lm
    echo "built $BUILD/smooth"
}

build_demo() {
    build_vqg
    echo "linking demo..."
    "$CC" "${CFLAGS[@]}" examples/demo.c -o "$BUILD/demo" \
        "$BUILD/libvqg.a" -lm
    echo "built $BUILD/demo"
}

build_gallery() {
    build_shot
    "./$BUILD/shot" "$OUT"
    build_fileapp
    "./$BUILD/fileapp" "$OUT"
    build_qeaf
    "./$BUILD/qeaf_showcase"
    build_amber
    "./$BUILD/amber_showcase"
    build_rust || exit 1
    echo "building gallery..."
    python tools/gallery.py
}

# The engine demo still compiles on its own, as a smaller proof.
build_engine() {
    echo "linking engine demo..."
    "$CC" -std=c99 -O2 -g -Iengine -Itools -w \
        engine/vqe.c engine/vqe_draw.c engine/vqe_font.c engine/vqe_display.c \
        engine/vqe_path.c tools/engine_demo.c tools/png_write.c \
        -o "$BUILD/engine_demo" -lz -lm
    echo "built $BUILD/engine_demo"
}

case "${1:-lib}" in
    lib)      build_vqg ;;
    shot)     build_shot ;;
    app)      build_fileapp
              "./$BUILD/fileapp" "$OUT" ;;
    contrast) build_contrast ;;
    widgets)  build_widgets ;;
    smooth)   build_smooth
              "./$BUILD/smooth" ;;
    check)    build_contrast; build_widgets; build_qeaf_check; build_amber_check; build_smooth
              "./$BUILD/contrast" && "./$BUILD/widgets" \
              && "./$BUILD/qeaf_check" && "./$BUILD/amber_check" \
              && "./$BUILD/smooth" \
              && build_rust_test ;;
    qeaf)     build_qeaf
              "./$BUILD/qeaf_showcase" ;;
    amber)    build_amber
              "./$BUILD/amber_showcase" ;;
    demo)     build_demo
              "./$BUILD/demo" "$OUT/demo.ppm" ;;
    package)  ./tools/package.sh ;;
    vqe)      python tools/vqe.py pack ;;
    rust)     build_rust ;;
    qeaf-check) build_qeaf_check
              "./$BUILD/qeaf_check" ;;
    amber-check) build_amber_check
              "./$BUILD/amber_check" ;;
    gallery)  build_gallery ;;
    engine-demo)  build_engine
                  "./$BUILD/engine_demo" "$OUT" ;;
    engine-check) build_engine
                  "./$BUILD/engine_demo" "$OUT" ;;
    clean)    rm -rf "$BUILD" "$OUT"; echo cleaned ;;
    *)
        echo "usage: $0 {lib|shot|app|contrast|widgets|smooth|qeaf|qeaf-check|amber|amber-check|demo|package|vqe|rust|check|gallery|engine-demo|engine-check|clean}" >&2
        exit 2
        ;;
esac
