#!/usr/bin/env bash
# VQGraphies - package script.
#
#   ./build.sh package      or      tools/package.sh
#
# Stages a complete release tree in dist/vqgraphies-<version>/ (public
# headers, prebuilt libvqg.a, pkg-config file, Makefile, sources, docs,
# examples, tools, Rust wrapper), verifies it from the outside, then writes:
#
#   dist/vqgraphies-<version>.tar.gz
#   dist/vqgraphies-<version>.zip
#   dist/SHA256SUMS.txt
#
# Then runs tools/vqe.py pack, which writes the component packages into
# dist/vqe/ (engine, vqg, qeaf, amber and the suite bundle, .vqe format 1).
#
# Templates for the generated files live in tools/package/.

set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if ! command -v gcc >/dev/null 2>&1; then
    for d in /c/msys64/ucrt64/bin /c/msys64/mingw64/bin; do
        if [ -x "$d/gcc.exe" ]; then
            export PATH="$d:$PATH"
            break
        fi
    done
fi
CC="${CC:-gcc}"
PY="${PYTHON:-python}"
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) EXE=".exe" ;;
    *)                    EXE="" ;;
esac

VERSION="$(sed -n 's/^#define VQG_VERSION_STRING "\([^"]*\)".*/\1/p' \
           include/vqg/vqg.h | head -n1)"
if [ -z "$VERSION" ]; then
    echo "package: cannot read VQG_VERSION_STRING from include/vqg/vqg.h" >&2
    exit 1
fi

NAME="vqgraphies-$VERSION"
DIST="$ROOT/dist"
STAGE="$DIST/$NAME"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/vqgpkg.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

echo "packaging $NAME..."

# --- 1. fresh static archive ------------------------------------------------
"$ROOT/build.sh" lib >/dev/null

# --- 2. stage the release tree ---------------------------------------------
rm -rf "$STAGE"
mkdir -p "$STAGE/include" "$STAGE/lib/pkgconfig" "$STAGE/src" "$STAGE/engine" \
         "$STAGE/tools" "$STAGE/examples" "$STAGE/docs" "$STAGE/rust/qeaf"

cp README.md build.sh "$STAGE/"
chmod +x "$STAGE/build.sh"
cp docs/*.md "$STAGE/docs/"
cp -R include/vqg include/qeaf include/amber "$STAGE/include/"
cp engine/vqe.h "$STAGE/include/vqe.h"
cp src/*.c src/*.h "$STAGE/src/"
cp engine/*.c engine/*.h "$STAGE/engine/"
cp -R engine/fonts engine/vendor "$STAGE/engine/"
cp tools/*.c tools/*.h tools/*.py "$STAGE/tools/"
cp -R tools/package "$STAGE/tools/package"
cp examples/*.c "$STAGE/examples/"
cp rust/qeaf/Cargo.toml rust/qeaf/Cargo.lock rust/qeaf/build.rs "$STAGE/rust/qeaf/"
cp -R rust/qeaf/src rust/qeaf/examples rust/qeaf/tests "$STAGE/rust/qeaf/"
cp build/libvqg.a "$STAGE/lib/libvqg.a"
printf '%s\n' "$VERSION" > "$STAGE/VERSION"

# --- 3. generated files -----------------------------------------------------
TARGET="$("$CC" -dumpmachine 2>/dev/null || echo unknown)"
CCINFO="$("$CC" --version 2>/dev/null | head -n1 || echo "$CC")"
sed "s/@VERSION@/$VERSION/g" \
    tools/package/vqgraphies.pc.in > "$STAGE/lib/pkgconfig/vqgraphies.pc"
sed "s/@VERSION@/$VERSION/g" \
    tools/package/Makefile > "$STAGE/Makefile"
sed -e "s/@VERSION@/$VERSION/g" \
    -e "s|@TARGET@|$TARGET|g" \
    -e "s|@CC@|$CCINFO|g" \
    tools/package/PACKAGE.md > "$STAGE/PACKAGE.md"

# --- 4. verify the package from the outside --------------------------------
echo "verifying: rebuild library and demo from the packaged sources..."
cp -R "$STAGE" "$WORK/pkg"
if ! (cd "$WORK/pkg" && ./build.sh demo >/dev/null 2>&1); then
    echo "package: packaged sources failed to build the demo" >&2
    exit 1
fi
[ -s "$WORK/pkg/out/demo.ppm" ] || {
    echo "package: demo did not write out/demo.ppm" >&2
    exit 1
}
"$PY" - "$WORK/pkg/out/demo.ppm" <<'PY'
import sys
raw = open(sys.argv[1], "rb").read()
parts = raw.split(b"\n", 3)
assert parts[0] == b"P6", "not a PPM"
w, h = map(int, parts[1].split())
data = parts[3]
assert len(data) == w * h * 3, "short PPM"
colours = {data[i:i + 3] for i in range(0, len(data), 3)}
amber = sum(1 for c in colours if c[0] > 200 and c[1] > 120 and c[2] < 140)
assert len(colours) > 8 and amber >= 1, "demo render looks blank"
print(f"  demo render: {w}x{h}, {len(colours)} colours")
PY

echo "verifying: consumer build against include/ + lib/libvqg.a..."
"$CC" -std=c99 -O2 -I"$STAGE/include" tools/package/smoke.c \
    "$STAGE/lib/libvqg.a" -lm -o "$WORK/smoke$EXE"
( cd "$STAGE" && "$WORK/smoke$EXE" )

if command -v pkg-config >/dev/null 2>&1; then
    echo "  pkg-config: $(PKG_CONFIG_PATH="$STAGE/lib/pkgconfig" \
        pkg-config --modversion vqgraphies) $(PKG_CONFIG_PATH="$STAGE/lib/pkgconfig" \
        pkg-config --cflags --libs vqgraphies)"
fi

# --- 5. archives ------------------------------------------------------------
echo "archiving..."
rm -f "$DIST/$NAME.tar.gz" "$DIST/$NAME.zip"
tar -czf "$DIST/$NAME.tar.gz" -C "$DIST" "$NAME"
"$PY" - "$DIST" "$NAME" <<'PY'
import os, sys, zipfile
dist, name = sys.argv[1], sys.argv[2]
root = os.path.join(dist, name)
out = os.path.join(dist, name + ".zip")
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
    for base, dirs, files in os.walk(root):
        dirs.sort()
        files.sort()
        for f in files:
            full = os.path.join(base, f)
            rel = os.path.relpath(full, dist).replace(os.sep, "/")
            z.write(full, rel)
PY
( cd "$DIST" && sha256sum "$NAME.tar.gz" "$NAME.zip" > SHA256SUMS.txt )

echo "done:"
ls -lh "$DIST/$NAME.tar.gz" "$DIST/$NAME.zip" "$DIST/SHA256SUMS.txt" | \
    awk '{ print "  " $9 "  " $5 }'
echo "  staged tree: $STAGE"

# --- 6. component packages (.vqe) ------------------------------------------
"$PY" "$ROOT/tools/vqe.py" pack
