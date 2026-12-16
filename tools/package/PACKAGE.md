# VQGraphies @VERSION@ — package guide

This archive is the VQGraphies @VERSION@ release: the VQGraphies drawing
library, the VQE engine it runs on, and both component layers (QEAF and AMBER),
as a ready-to-link package with sources.

Packed on @TARGET@ with @CC@; the prebuilt archive in `lib/` targets that
platform. Other platforms build from source with `make` or `./build.sh lib`.

## Layout

| Path | Contents |
| --- | --- |
| `include/vqg/` | VQGraphies public headers |
| `include/qeaf/` | QEAFIVELS component headers |
| `include/amber/` | AMBER component header |
| `include/vqe.h` | VQE engine public header (single-include-path layout) |
| `lib/libvqg.a` | prebuilt static archive: library + engine + components |
| `lib/pkgconfig/vqgraphies.pc` | pkg-config metadata, relocatable |
| `src/`, `engine/` | full C sources and engine assets (fonts, stb_truetype) |
| `examples/` | `hello.c` (vocabulary sample) and `demo.c` (headless PPM render) |
| `tools/` | showcases, checks, gallery builder, `.vqe` packer (`vqe.py`), package script and templates |
| `docs/` | library documentation, including `AMBER.md` and `QEAF.md` |
| `rust/qeaf/` | safe Rust wrapper crate (no build artefacts) |
| `Makefile`, `build.sh` | two equivalent build entry points |

## Use the prebuilt archive

One include directory, one archive, no zlib needed for the library itself:

```sh
gcc -std=c99 -O2 -Iinclude examples/demo.c lib/libvqg.a -lm -o demo
./demo demo.ppm          # run from the package root so engine/fonts is found
```

```c
#include "amber/amber.h"     /* or "qeaf/qeaf.h", "vqg/vqg.h" */
```

With pkg-config:

```sh
export PKG_CONFIG_PATH="$PWD/lib/pkgconfig"
gcc app.c $(pkg-config --cflags --libs vqgraphies) -o app
```

The archive is self-contained: VQGraphies, the VQE engine and the component
layers live in `libvqg.a`. Only `-lm` is required. Tools that write PNGs also
need `-lz` and `tools/png_write.c`.

## Make targets

```sh
make            # rebuild build/libvqg.a from src/ + engine/
make demo       # build and run examples/demo.c -> demo.ppm
make install    # PREFIX=/usr/local: headers, archive, .pc, docs
make clean
```

`make demo` needs `engine/fonts/Montserrat-Medium.ttf`, which is shipped in
`engine/fonts/`. Run it from the package root.

## Rebuild everything with the original script

`build.sh` is the repository's own driver and works unchanged inside the
package:

```sh
./build.sh lib        # build/libvqg.a
./build.sh demo       # build/demo, writes out/demo.ppm
./build.sh check      # contrast, widgets, QEAF, AMBER, smoothness, Rust wrapper
./build.sh amber      # out/amber-dark.png, out/amber-light.png
./build.sh qeaf       # out/qeaf-*.png
./build.sh gallery    # every sheet and out/gallery.html
```

`./build.sh check` runs the Rust crate tests as well, which needs `cargo`.

## Component packages (.vqe)

The same tree also packs into Android-style library archives, one per layer
plus a suite bundle (see `docs/VQE.md`):

```sh
python tools/vqe.py pack                    # or ./build.sh vqe
python tools/vqe.py resolve dist/vqe/vqgraphies-amber-@VERSION@.vqe build/amber
cd build/amber && gcc -std=c99 -O2 -Iinclude examples/demo.c \
    lib/libamber.a lib/libqeaf.a lib/libvqe.a -lm -o demo && ./demo demo.ppm
```

`dist/vqe/` then holds `vqgraphies-engine-@VERSION@.vqe`, `-vqg-`, `-qeaf-`,
`-amber-` and the bundle `vqgraphies-@VERSION@.vqe`. Packing needs `gcc`, `ar` and
Python 3.

## What was verified before packing

- `lib/libvqg.a` was built from the shipped sources by `./build.sh lib`.
- A copy of this package rebuilt the library and demo from source with
  `./build.sh demo`.
- `tools/package/smoke.c` compiled against only `include/` and `lib/libvqg.a`
  with `-lm` and ran: version match, AMBER pixels present, QEAF linked.
- The full in-repo suite passed: contrast 120, widgets 742, QEAF 76, AMBER
  122, smoothness 63.
- `python tools/vqe.py pack` built the five `.vqe` packages and linked a
  consumer per layer from fresh resolved trees.

## Third-party assets

- `engine/fonts/Montserrat-Medium.ttf` — SIL Open Font License 1.1, see
  `engine/fonts/NOTICE.md`. It must stay with the engine.
- `engine/vendor/stb_truetype.h` — public domain / MIT; the licence text is in
  the header itself.

No other third-party code is included. See `README.md` for the library
overview and `docs/` for the guides.
