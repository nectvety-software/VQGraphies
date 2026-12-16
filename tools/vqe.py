#!/usr/bin/env python3
"""
VQGraphies .vqe component packages (VQE format 1).

A .vqe is to VQGraphies what .aar / .jar is to Android: a ZIP that carries one
library layer -- its manifest, public headers, prebuilt archive, sources,
assets and docs -- so a consumer can depend on it without the VQGraphies tree.

    manifest.vqe.json   package identity, dependencies, components, paths
    checksums.sha256    SHA-256 of every other entry
    include/            public headers
    lib/                prebuilt static archive for this layer
    src/                layer sources (rebuild from source)
    assets/             runtime assets (fonts), installed per manifest
    docs/, examples/    documentation and samples

Commands:
    pack     build every layer archive and write dist/vqe/*.vqe (+ suite bundle)
    list     list the manifest summary and entries of a .vqe (like `jar tf`)
    verify   validate manifest, checksums and declared paths
    extract  unpack one .vqe into a directory
    resolve  unpack a package and its dependencies into one consumer tree

Layout: engine (libvqe.a) <- vqg (libvqg.a), qeaf (libqeaf.a) <- amber
(libamber.a). The bundle org.vqgraphies carries all four as payload/*.vqe.
"""

from __future__ import annotations

import argparse
import glob
import hashlib
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD_DIR = os.path.join(ROOT, "build", "vqe")
DIST_DIR = os.path.join(ROOT, "dist", "vqe")
MANIFEST_NAME = "manifest.vqe.json"
CHECKSUMS_NAME = "checksums.sha256"
LOCK_NAME = "vqe-resolve.json"
FORMAT_NAME = "vqe"
FORMAT_VERSION = 1
ZIP_DATE = (2024, 1, 1, 0, 0, 0)
KINDS = ("engine", "component", "bundle")

ID_RE = re.compile(r"^[a-z0-9]+(\.[a-z0-9][a-z0-9-]*)+$")
VERSION_RE = re.compile(r"^\d+\.\d+\.\d+$")
CONSTRAINT_RE = re.compile(r"^(=|>=)?\d+\.\d+\.\d+$")
CHECKSUM_RE = re.compile(r"^([0-9a-f]{64})  (.+)$")

CFLAGS = ["-std=c99", "-O2", "-g", "-Iinclude", "-Iengine", "-I.", "-w"]


class VqeError(Exception):
    pass


def fail(msg):
    raise VqeError(msg)


# ---------------------------------------------------------------------------
# small helpers
# ---------------------------------------------------------------------------

def read_bytes(path):
    with open(path, "rb") as f:
        return f.read()


def read_text(path):
    with open(path, "r", encoding="utf-8") as f:
        return f.read()


def read_version():
    text = read_text(os.path.join(ROOT, "include", "vqg", "vqg.h"))
    m = re.search(r'#define VQG_VERSION_STRING "([^"]+)"', text)
    if not m:
        fail("cannot read VQG_VERSION_STRING from include/vqg/vqg.h")
    return m.group(1)


def toolchain_env():
    env = os.environ.copy()
    if shutil.which("gcc") and shutil.which("ar"):
        return env
    cands = []
    if env.get("VQE_TOOLCHAIN"):
        cands.append(env["VQE_TOOLCHAIN"])
    for drive in ("C:", "D:"):
        for base in ("msys64", "msys32"):
            for flavor in ("ucrt64", "mingw64", "mingw32", "clang64"):
                cands.append(os.path.join(drive + os.sep, base, flavor, "bin"))
    for d in cands:
        if os.path.isfile(os.path.join(d, "gcc.exe")) or os.path.isfile(os.path.join(d, "gcc")):
            env["PATH"] = d + os.pathsep + env.get("PATH", "")
            return env
    fail("gcc/ar not found; set VQE_TOOLCHAIN to the toolchain bin directory")


def run(cmd, env=None, cwd=ROOT):
    proc = subprocess.run(cmd, cwd=cwd, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, errors="replace")
    if proc.returncode != 0:
        fail("command failed: %s\n%s" % (" ".join(cmd), proc.stdout.rstrip()))
    return proc


def arch_for(target):
    t = target.lower()
    if t.startswith("x86_64") or t.startswith("amd64"):
        return "x86_64"
    if t.startswith("aarch64") or t.startswith("arm64"):
        return "arm64"
    if t.startswith("i686") or t.startswith("i386") or t.startswith("x86"):
        return "x86"
    if t.startswith("arm"):
        return "arm"
    return t.split("-")[0]


def version_tuple(v):
    return tuple(int(x) for x in v.split("."))


def satisfies(version, constraint):
    c = constraint.strip()
    if c.startswith(">="):
        return version_tuple(version) >= version_tuple(c[2:].strip())
    if c.startswith("="):
        return version == c[1:].strip()
    return version == c


# ---------------------------------------------------------------------------
# layer packages
# ---------------------------------------------------------------------------

def _vqg_headers():
    names = ("vqg.h", "vqg_types.h", "vqg_skin.h", "vqg_paint.h", "vqg_node.h",
             "vqg_kit.h", "vqg_view.h")
    return ["include/vqg/" + n for n in names]


def layer_specs(version):
    """The four library layers, in build order (engine first)."""
    vqg_hdrs = _vqg_headers()
    layers = []

    layers.append({
        "key": "engine",
        "id": "org.vqgraphies.engine",
        "file": "vqgraphies-engine-{v}.vqe",
        "name": "VQE engine",
        "kind": "engine",
        "description": "VQE: the in-repo rendering engine under VQGraphies, QEAF "
                       "and AMBER (nodes, drawing, fonts, display, vector paths).",
        "lib": "libvqe.a",
        "sources": ["engine/vqe.c", "engine/vqe_draw.c", "engine/vqe_font.c",
                    "engine/vqe_display.c", "engine/vqe_path.c"],
        "copy": [
            ("include/vqe.h", "engine/vqe.h"),
            ("src/vqe.c", "engine/vqe.c"),
            ("src/vqe_draw.c", "engine/vqe_draw.c"),
            ("src/vqe_font.c", "engine/vqe_font.c"),
            ("src/vqe_display.c", "engine/vqe_display.c"),
            ("src/vqe_path.c", "engine/vqe_path.c"),
            ("src/vqe_internal.h", "engine/vqe_internal.h"),
            ("src/vendor/stb_truetype.h", "engine/vendor/stb_truetype.h"),
            ("assets/fonts/Montserrat-Medium.ttf", "engine/fonts/Montserrat-Medium.ttf"),
            ("assets/fonts/NOTICE.md", "engine/fonts/NOTICE.md"),
            ("docs/ENGINE.md", "docs/ENGINE.md"),
        ],
        "headers": ["include/vqe.h"],
        "components": [
            ("runtime", "vqe_node_*", "include/vqe.h",
             "Nodes, styles, input, timers and hit-testing"),
            ("draw", "vqe__draw_node", "include/vqe.h",
             "Rasteriser: shapes, text, images, clipping, layers"),
            ("font", "vqe_font_*", "include/vqe.h",
             "stb_truetype font cache, glyph layout and wrapping"),
            ("display", "vqe_display_*", "include/vqe.h",
             "Framebuffer displays, layout refresh and frame timing"),
            ("path", "vqe_path_*", "include/vqe.h",
             "Vector path nodes with gradient fills"),
        ],
        "assets": [
            {"path": "assets/fonts/Montserrat-Medium.ttf", "role": "font",
             "install": "engine/fonts/Montserrat-Medium.ttf"},
            {"path": "assets/fonts/NOTICE.md", "role": "notice",
             "install": "engine/fonts/NOTICE.md"},
        ],
        "docs": ["docs/ENGINE.md"],
        "examples": [],
        "deps": [],
        "system": ["-lm"],
    })

    layers.append({
        "key": "vqg",
        "id": "org.vqgraphies.vqg",
        "file": "vqgraphies-vqg-{v}.vqe",
        "name": "VQGraphies core",
        "kind": "component",
        "description": "VQGraphies core drawing vocabulary: skins, paint roles, "
                       "nodes, kits and view widgets on the VQE engine.",
        "lib": "libvqg.a",
        "sources": ["src/vqg.c", "src/vqg_kit.c", "src/vqg_node.c",
                    "src/vqg_paint.c", "src/vqg_skin.c", "src/vqg_view.c"],
        "copy": [(h, h) for h in vqg_hdrs] + [
            ("src/vqg.c", "src/vqg.c"),
            ("src/vqg_kit.c", "src/vqg_kit.c"),
            ("src/vqg_node.c", "src/vqg_node.c"),
            ("src/vqg_paint.c", "src/vqg_paint.c"),
            ("src/vqg_skin.c", "src/vqg_skin.c"),
            ("src/vqg_view.c", "src/vqg_view.c"),
            ("src/vqg_look.h", "src/vqg_look.h"),
            ("docs/GUIDE.md", "docs/GUIDE.md"),
            ("docs/API.md", "docs/API.md"),
            ("docs/LAYOUT.md", "docs/LAYOUT.md"),
            ("docs/NAMING.md", "docs/NAMING.md"),
            ("examples/hello.c", "examples/hello.c"),
        ],
        "headers": vqg_hdrs,
        "components": [
            ("skin", "vqg_skin_*", "include/vqg/vqg_skin.h",
             "Skins: palettes, type and metric ramps, shape traits, vqg_skin_wear"),
            ("paint", "vqg_paint_*", "include/vqg/vqg_paint.h",
             "Paint: surfaces, text, chips and action looks resolved through the skin"),
            ("node", "vqg_node_*", "include/vqg/vqg_node.h",
             "Node tree: surfaces, text, actions, chips, rows, columns, sizing"),
            ("kit", "vqg_kit_*", "include/vqg/vqg_kit.h",
             "Composite kits: headers, tabs, stats, lists, forms, sheets"),
            ("view_card", "vqg_card_new", "include/vqg/vqg_view.h", "Card view"),
            ("view_dialog", "vqg_dialog_new", "include/vqg/vqg_view.h", "Dialog view"),
            ("view_list", "vqg_list_new", "include/vqg/vqg_view.h", "List view"),
            ("view_filelist", "vqg_filelist_new", "include/vqg/vqg_view.h", "File list view"),
            ("view_button", "vqg_button_new", "include/vqg/vqg_view.h", "Push button"),
            ("view_textbox", "vqg_textbox_new", "include/vqg/vqg_view.h", "Text box"),
            ("view_picker", "vqg_picker_new", "include/vqg/vqg_view.h", "Dropdown picker"),
            ("view_toggle", "vqg_toggle_new", "include/vqg/vqg_view.h", "Toggle switch"),
            ("view_check", "vqg_check_new", "include/vqg/vqg_view.h", "Check row"),
            ("view_slide", "vqg_slide_new", "include/vqg/vqg_view.h", "Slider"),
            ("view_meter", "vqg_meter_new", "include/vqg/vqg_view.h", "Meter"),
            ("view_badge", "vqg_badge_new", "include/vqg/vqg_view.h", "Badge"),
            ("view_avatar", "vqg_avatar_new", "include/vqg/vqg_view.h", "Avatar"),
            ("view_divider", "vqg_divider_new", "include/vqg/vqg_view.h", "Divider"),
            ("view_spacer", "vqg_spacer_new", "include/vqg/vqg_view.h", "Spacer"),
        ],
        "assets": [],
        "docs": ["docs/GUIDE.md", "docs/API.md", "docs/LAYOUT.md", "docs/NAMING.md"],
        "examples": ["examples/hello.c"],
        "deps": [("org.vqgraphies.engine",)],
        "system": [],
    })

    layers.append({
        "key": "qeaf",
        "id": "org.vqgraphies.qeaf",
        "file": "vqgraphies-qeaf-{v}.vqe",
        "name": "QEAF component library",
        "kind": "component",
        "description": "QEAF: 18 named components with light and dark themes, "
                       "three sizes, five states and overlay animation.",
        "lib": "libqeaf.a",
        "sources": ["src/qeaf.c", "src/qeaf_controls.c", "src/qeaf_overlay.c",
                    "src/qeaf_rs.c"],
        "copy": [
            ("include/qeaf/qeaf.h", "include/qeaf/qeaf.h"),
            ("include/qeaf/qeaf_rs.h", "include/qeaf/qeaf_rs.h"),
            ("src/qeaf.c", "src/qeaf.c"),
            ("src/qeaf_controls.c", "src/qeaf_controls.c"),
            ("src/qeaf_overlay.c", "src/qeaf_overlay.c"),
            ("src/qeaf_rs.c", "src/qeaf_rs.c"),
            ("src/qeaf_internal.h", "src/qeaf_internal.h"),
            ("docs/QEAF.md", "docs/QEAF.md"),
        ],
        "headers": ["include/qeaf/qeaf.h", "include/qeaf/qeaf_rs.h"],
        "components": [
            ("button", "qeaf_button", "include/qeaf/qeaf.h", "Push button"),
            ("icon_button", "qeaf_icon_button", "include/qeaf/qeaf.h", "Icon button"),
            ("card", "qeaf_card", "include/qeaf/qeaf.h", "Card"),
            ("panel", "qeaf_panel", "include/qeaf/qeaf.h", "Panel"),
            ("dialog", "qeaf_dialog", "include/qeaf/qeaf.h", "Dialog"),
            ("bottom_sheet", "qeaf_bottom_sheet", "include/qeaf/qeaf.h", "Bottom sheet"),
            ("navigation_bar", "qeaf_navigation_bar", "include/qeaf/qeaf.h", "Navigation bar"),
            ("status_bar", "qeaf_status_bar", "include/qeaf/qeaf.h", "Status bar"),
            ("slider", "qeaf_slider", "include/qeaf/qeaf.h", "Slider"),
            ("switch", "qeaf_switch", "include/qeaf/qeaf.h", "Switch"),
            ("checkbox", "qeaf_checkbox", "include/qeaf/qeaf.h", "Checkbox"),
            ("progress", "qeaf_progress", "include/qeaf/qeaf.h", "Progress bar"),
            ("notification", "qeaf_notification", "include/qeaf/qeaf.h", "Notification"),
            ("widget", "qeaf_widget", "include/qeaf/qeaf.h", "Widget tile"),
            ("app_icon", "qeaf_app_icon", "include/qeaf/qeaf.h", "App icon"),
            ("search_bar", "qeaf_search_bar", "include/qeaf/qeaf.h", "Search bar"),
            ("list_item", "qeaf_list_item", "include/qeaf/qeaf.h", "List item"),
            ("context_menu", "qeaf_context_menu", "include/qeaf/qeaf.h", "Context menu"),
        ],
        "assets": [],
        "docs": ["docs/QEAF.md"],
        "examples": [],
        "deps": [("org.vqgraphies.engine",)],
        "system": [],
    })

    layers.append({
        "key": "amber",
        "id": "org.vqgraphies.amber",
        "file": "vqgraphies-amber-{v}.vqe",
        "name": "VQGraphies AMBER",
        "kind": "component",
        "description": "AMBER: 14 instrument-style components in charcoal and "
                       "cream, with an amber accent and gauge geometry.",
        "lib": "libamber.a",
        "sources": ["src/amber.c", "src/amber_parts.c"],
        "copy": [
            ("include/amber/amber.h", "include/amber/amber.h"),
            ("src/amber.c", "src/amber.c"),
            ("src/amber_parts.c", "src/amber_parts.c"),
            ("src/amber_internal.h", "src/amber_internal.h"),
            ("docs/AMBER.md", "docs/AMBER.md"),
            ("examples/demo.c", "examples/demo.c"),
        ],
        "headers": ["include/amber/amber.h"],
        "components": [
            ("card", "amber_card", "include/amber/amber.h", "Framed instrument card"),
            ("ring", "amber_ring", "include/amber/amber.h", "Single progress ring"),
            ("rings", "amber_rings", "include/amber/amber.h", "Concentric multi-ring gauge"),
            ("dial", "amber_dial", "include/amber/amber.h", "Tick dial with sweep"),
            ("bars", "amber_bars", "include/amber/amber.h", "Gradient bar meter"),
            ("trend", "amber_trend", "include/amber/amber.h", "Trend line with fill"),
            ("slider", "amber_slider", "include/amber/amber.h", "Drag slider"),
            ("meter", "amber_meter", "include/amber/amber.h", "Track meter"),
            ("toggle", "amber_toggle", "include/amber/amber.h", "Toggle switch"),
            ("pill", "amber_pill", "include/amber/amber.h", "Action pill in four variants"),
            ("blob", "amber_blob", "include/amber/amber.h", "Organic halo blob"),
            ("tile", "amber_tile", "include/amber/amber.h", "Icon tile"),
            ("row", "amber_row", "include/amber/amber.h", "Label/value row"),
            ("icon", "amber_icon", "include/amber/amber.h", "Glyph icon"),
        ],
        "assets": [],
        "docs": ["docs/AMBER.md"],
        "examples": ["examples/demo.c"],
        "deps": [("org.vqgraphies.engine",), ("org.vqgraphies.qeaf",)],
        "system": [],
    })

    for layer in layers:
        layer["file"] = layer["file"].format(v=version)
    return layers


def build_layer(layer, env):
    objdir = os.path.join(BUILD_DIR, layer["key"])
    os.makedirs(objdir, exist_ok=True)
    objs = []
    for src in layer["sources"]:
        obj = os.path.join(objdir, os.path.splitext(os.path.basename(src))[0] + ".o")
        run(["gcc", *CFLAGS, "-c", src, "-o", obj], env=env)
        objs.append(obj)
    archive = os.path.join(BUILD_DIR, layer["lib"])
    if os.path.exists(archive):
        os.remove(archive)
    run(["ar", "rcs", archive, *objs], env=env)
    return archive


def layer_manifest(layer, version, arch, target):
    return {
        "format": FORMAT_NAME,
        "format_version": FORMAT_VERSION,
        "id": layer["id"],
        "name": layer["name"],
        "version": version,
        "kind": layer["kind"],
        "description": layer["description"],
        "architecture": [arch],
        "target": target,
        "dependencies": [{"id": d[0], "version": "=" + version} for d in layer["deps"]],
        "components": [
            {"name": n, "symbol": s, "header": h, "summary": d}
            for (n, s, h, d) in layer["components"]
        ],
        "include_dirs": ["include"],
        "headers": list(layer["headers"]),
        "libs": [{
            "group": layer["key"],
            "path": "lib/" + layer["lib"],
            "type": "static",
            "system": list(layer["system"]),
        }],
        "assets": [dict(a) for a in layer["assets"]],
        "docs": list(layer["docs"]),
        "examples": list(layer["examples"]),
    }


def layer_entries(layer, version, arch, target, archive):
    entries = {}
    for dst, src in layer["copy"]:
        full = os.path.join(ROOT, *src.split("/"))
        if not os.path.isfile(full):
            fail(f"layer {layer['key']}: missing source file {src}")
        entries[dst] = read_bytes(full)
    entries["lib/" + layer["lib"]] = read_bytes(archive)
    return finalize_entries(entries, layer_manifest(layer, version, arch, target))


def bundle_entries(version, arch, target, layers):
    entries = {}
    entries["README.md"] = read_bytes(os.path.join(ROOT, "README.md"))
    docs = []
    for full in sorted(glob.glob(os.path.join(ROOT, "docs", "*.md"))):
        rel = "docs/" + os.path.basename(full)
        entries[rel] = read_bytes(full)
        docs.append(rel)
    entries["examples/smoke.c"] = read_bytes(os.path.join(ROOT, "tools", "package", "smoke.c"))

    members = []
    for layer in layers:
        path = "payload/" + layer["file"]
        entries[path] = read_bytes(os.path.join(DIST_DIR, layer["file"]))
        members.append({"id": layer["id"], "version": version, "path": path})

    manifest = {
        "format": FORMAT_NAME,
        "format_version": FORMAT_VERSION,
        "id": "org.vqgraphies",
        "name": "VQGraphies",
        "version": version,
        "kind": "bundle",
        "description": "The complete VQGraphies suite as one bundle: VQE engine, "
                       "VQGraphies core, QEAF and AMBER.",
        "architecture": [arch],
        "target": target,
        "dependencies": [{"id": l["id"], "version": "=" + version} for l in layers],
        "members": members,
        "components": [],
        "include_dirs": [],
        "headers": [],
        "libs": [],
        "assets": [],
        "docs": docs,
        "examples": ["examples/smoke.c"],
    }
    return finalize_entries(entries, manifest)


# ---------------------------------------------------------------------------
# container: manifest, checksums, zip
# ---------------------------------------------------------------------------

def finalize_entries(entries, manifest):
    out = dict(entries)
    out[MANIFEST_NAME] = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    sums = []
    for name in sorted(out):
        sums.append(f"{hashlib.sha256(out[name]).hexdigest()}  {name}")
    out[CHECKSUMS_NAME] = ("\n".join(sums) + "\n").encode("utf-8")
    return out


def write_vqe(path, entries):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    order = [MANIFEST_NAME]
    order += sorted(k for k in entries if k not in (MANIFEST_NAME, CHECKSUMS_NAME))
    order += [CHECKSUMS_NAME]
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for name in order:
            info = zipfile.ZipInfo(name, date_time=ZIP_DATE)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.create_system = 3
            info.external_attr = (0o100644 & 0xFFFF) << 16
            z.writestr(info, entries[name])


def check_entry_name(name, label):
    if name.startswith("/") or "\\" in name or ":" in name:
        fail(f"{label}: unsafe entry name {name!r}")
    if any(p in ("", ".", "..") for p in name.split("/")):
        fail(f"{label}: unsafe entry name {name!r}")


def read_zip_bytes(data, label):
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
    except zipfile.BadZipFile as e:
        fail(f"{label}: not a zip/.vqe archive ({e})")
    with z:
        bad = z.testzip()
        if bad is not None:
            fail(f"{label}: corrupt entry {bad!r}")
        names = z.namelist()
        if len(set(names)) != len(names):
            fail(f"{label}: duplicate zip entries")
        entries = {}
        for n in names:
            if n.endswith("/"):
                continue
            check_entry_name(n, label)
            entries[n] = z.read(n)
        return entries


def read_zip_file(path, label=None):
    label = label or os.path.basename(path)
    if not os.path.isfile(path):
        fail(f"no such package: {path}")
    return read_zip_bytes(read_bytes(path), label)


def parse_checksums(data, label):
    out = {}
    for i, line in enumerate(data.decode("utf-8").splitlines(), 1):
        if not line.strip():
            continue
        m = CHECKSUM_RE.match(line)
        if not m:
            fail(f"{label}: {CHECKSUMS_NAME}:{i}: malformed line")
        if m.group(2) in out:
            fail(f"{label}: {CHECKSUMS_NAME}: duplicate entry {m.group(2)}")
        out[m.group(2)] = m.group(1)
    return out


def verify_package(entries, label):
    """Validate a .vqe (manifest, checksums, declared paths). Returns manifest."""
    if MANIFEST_NAME not in entries:
        fail(f"{label}: missing {MANIFEST_NAME}")
    if CHECKSUMS_NAME not in entries:
        fail(f"{label}: missing {CHECKSUMS_NAME}")

    sums = parse_checksums(entries[CHECKSUMS_NAME], label)
    files = set(entries) - {CHECKSUMS_NAME}
    missing = sorted(set(sums) - files)
    extra = sorted(files - set(sums))
    if missing:
        fail(f"{label}: {CHECKSUMS_NAME} lists missing entries: {', '.join(missing)}")
    if extra:
        fail(f"{label}: entries not covered by {CHECKSUMS_NAME}: {', '.join(extra)}")
    for name in sorted(files):
        if hashlib.sha256(entries[name]).hexdigest() != sums[name]:
            fail(f"{label}: checksum mismatch: {name}")

    try:
        manifest = json.loads(entries[MANIFEST_NAME].decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as e:
        fail(f"{label}: {MANIFEST_NAME} is not valid JSON ({e})")
    if not isinstance(manifest, dict):
        fail(f"{label}: {MANIFEST_NAME} must be a JSON object")

    required = ("format", "format_version", "id", "name", "version", "kind",
                "description", "architecture", "target", "dependencies",
                "components", "include_dirs", "headers", "libs", "assets",
                "docs", "examples")
    for key in required:
        if key not in manifest:
            fail(f"{label}: manifest misses '{key}'")
    if manifest["format"] != FORMAT_NAME:
        fail(f"{label}: manifest format must be {FORMAT_NAME!r}")
    if manifest["format_version"] != FORMAT_VERSION or isinstance(manifest["format_version"], bool):
        fail(f"{label}: manifest format_version must be {FORMAT_VERSION}")
    if not isinstance(manifest["id"], str) or not ID_RE.match(manifest["id"]):
        fail(f"{label}: manifest id {manifest['id']!r} is not a reverse-DNS id")
    for key in ("name", "description", "target"):
        if not isinstance(manifest[key], str) or not manifest[key].strip():
            fail(f"{label}: manifest '{key}' must be a non-empty string")
    if not isinstance(manifest["version"], str) or not VERSION_RE.match(manifest["version"]):
        fail(f"{label}: manifest version {manifest['version']!r} is not X.Y.Z")
    kind = manifest["kind"]
    if kind not in KINDS:
        fail(f"{label}: manifest kind must be one of {', '.join(KINDS)}")
    if (not isinstance(manifest["architecture"], list) or not manifest["architecture"]
            or not all(isinstance(a, str) and a for a in manifest["architecture"])):
        fail(f"{label}: manifest architecture must be a non-empty string list")

    def need(path, what):
        if not isinstance(path, str) or path not in entries:
            fail(f"{label}: manifest {what} refers to missing entry {path!r}")

    def str_list(key):
        val = manifest[key]
        if not isinstance(val, list) or not all(isinstance(x, str) for x in val):
            fail(f"{label}: manifest '{key}' must be a string list")
        return val

    deps = manifest["dependencies"]
    if not isinstance(deps, list):
        fail(f"{label}: manifest 'dependencies' must be a list")
    seen_deps = set()
    for dep in deps:
        if not isinstance(dep, dict) or "id" not in dep or "version" not in dep:
            fail(f"{label}: dependency entries need 'id' and 'version'")
        if not isinstance(dep["id"], str) or not ID_RE.match(dep["id"]):
            fail(f"{label}: dependency id {dep['id']!r} is not a reverse-DNS id")
        if not isinstance(dep["version"], str) or not CONSTRAINT_RE.match(dep["version"]):
            fail(f"{label}: dependency {dep['id']} has bad version constraint {dep['version']!r}")
        if dep["id"] in seen_deps:
            fail(f"{label}: duplicate dependency {dep['id']}")
        seen_deps.add(dep["id"])

    for key in ("docs", "examples"):
        for p in str_list(key):
            need(p, key[:-1])

    for inc in str_list("include_dirs"):
        prefix = inc.rstrip("/") + "/"
        if inc in ("", ".", "/") or not any(n.startswith(prefix) for n in entries):
            fail(f"{label}: include_dir {inc!r} holds no entries")

    components = manifest["components"]
    if not isinstance(components, list):
        fail(f"{label}: manifest 'components' must be a list")
    seen_comp = set()
    for comp in components:
        if not isinstance(comp, dict):
            fail(f"{label}: component entries must be objects")
        for field in ("name", "symbol", "header", "summary"):
            if not isinstance(comp.get(field), str) or not comp[field].strip():
                fail(f"{label}: component entry misses '{field}'")
        if comp["name"] in seen_comp:
            fail(f"{label}: duplicate component {comp['name']}")
        seen_comp.add(comp["name"])
        need(comp["header"], f"component {comp['name']} header")

    for h in str_list("headers"):
        need(h, "header")

    libs = manifest["libs"]
    if not isinstance(libs, list):
        fail(f"{label}: manifest 'libs' must be a list")
    for lib in libs:
        if not isinstance(lib, dict):
            fail(f"{label}: lib entries must be objects")
        for field in ("group", "path", "type"):
            if not isinstance(lib.get(field), str) or not lib[field]:
                fail(f"{label}: lib entry misses '{field}'")
        if lib["type"] != "static":
            fail(f"{label}: lib {lib['path']}: unsupported type {lib['type']!r} (only 'static')")
        need(lib["path"], "lib")
        sysflags = lib.get("system", [])
        if not isinstance(sysflags, list) or not all(isinstance(f, str) for f in sysflags):
            fail(f"{label}: lib {lib['path']}: 'system' must be a string list")

    assets = manifest["assets"]
    if not isinstance(assets, list):
        fail(f"{label}: manifest 'assets' must be a list")
    for asset in assets:
        if not isinstance(asset, dict):
            fail(f"{label}: asset entries must be objects")
        for field in ("path", "role", "install"):
            if not isinstance(asset.get(field), str) or not asset[field]:
                fail(f"{label}: asset entry misses '{field}'")
        need(asset["path"], "asset")
        inst = asset["install"]
        if inst.startswith("/") or "\\" in inst or ":" in inst or \
                any(p in ("", ".", "..") for p in inst.split("/")):
            fail(f"{label}: asset install path {inst!r} is unsafe")

    if kind == "bundle":
        if components or libs or manifest["headers"]:
            fail(f"{label}: a bundle carries members, not components, headers or libs")
        members = manifest.get("members")
        if not isinstance(members, list) or not members:
            fail(f"{label}: a bundle needs a non-empty 'members' list")
        seen_mem = set()
        for mem in members:
            if not isinstance(mem, dict):
                fail(f"{label}: member entries must be objects")
            for field in ("id", "version", "path"):
                if not isinstance(mem.get(field), str) or not mem[field]:
                    fail(f"{label}: member entry misses '{field}'")
            if mem["id"] in seen_mem:
                fail(f"{label}: duplicate member {mem['id']}")
            seen_mem.add(mem["id"])
            need(mem["path"], "member")
            child_label = f"{label} -> {mem['path']}"
            child = verify_package(read_zip_bytes(entries[mem["path"]], child_label), child_label)
            if child["id"] != mem["id"] or child["version"] != mem["version"]:
                fail(f"{label}: member {mem['path']} is {child['id']} {child['version']}, "
                     f"manifest says {mem['id']} {mem['version']}")
            if child["kind"] == "bundle":
                fail(f"{label}: member {mem['path']} is a nested bundle")
    else:
        if manifest.get("members"):
            fail(f"{label}: only bundles may declare 'members'")
        if not manifest["headers"] or not libs:
            fail(f"{label}: a {kind} package needs at least one header and one lib")

    return manifest


def verify_file(path):
    entries = read_zip_file(path)
    manifest = verify_package(entries, os.path.basename(path))
    return entries, manifest


# ---------------------------------------------------------------------------
# consumer side: extract + resolve
# ---------------------------------------------------------------------------

class Package:
    def __init__(self, entries, label):
        self.entries = entries
        self.label = label
        verify_package(entries, label)
        self.manifest = json.loads(entries[MANIFEST_NAME].decode("utf-8"))

    @property
    def id(self):
        return self.manifest["id"]

    @property
    def version(self):
        return self.manifest["version"]


def ensure_empty_target(out_dir):
    out_abs = os.path.abspath(out_dir)
    if os.path.exists(out_abs):
        if not os.path.isdir(out_abs):
            fail(f"{out_dir} exists and is not a directory")
        if os.listdir(out_abs):
            fail(f"{out_dir} exists and is not empty")
    os.makedirs(out_abs, exist_ok=True)
    return out_abs


def extract_package(pkg_path, out_dir):
    entries, manifest = verify_file(pkg_path)
    out_abs = ensure_empty_target(out_dir)
    for name in sorted(entries):
        dest = os.path.join(out_abs, *name.split("/"))
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "wb") as f:
            f.write(entries[name])
    return manifest


def resolve(pkg_path, out_dir, repo_dir=None):
    """Unpack a package plus transitive dependencies into one consumer tree.

    Returns the lock metadata (also written to <out>/vqe-resolve.json):
    packages in link order (dependents first), libs, system flags, assets.
    """
    index = {}

    def register(pkg):
        if pkg.id in index:
            if index[pkg.id].entries != pkg.entries:
                fail(f"resolve: two different packages claim id {pkg.id}")
            return
        index[pkg.id] = pkg
        for mem in pkg.manifest.get("members", []):
            data = pkg.entries[mem["path"]]
            child = Package(read_zip_bytes(data, f"{pkg.label} -> {mem['path']}"), mem["path"])
            register(child)

    root_abs = os.path.abspath(pkg_path)
    root_pkg = Package(read_zip_file(pkg_path), os.path.basename(pkg_path))
    register(root_pkg)

    repo = os.path.abspath(repo_dir) if repo_dir else os.path.dirname(root_abs)

    def lookup(pid):
        if pid in index:
            return index[pid]
        if os.path.isdir(repo):
            for fn in sorted(os.listdir(repo)):
                if not fn.endswith(".vqe"):
                    continue
                full = os.path.join(repo, fn)
                if os.path.abspath(full) == root_abs:
                    continue
                try:
                    with zipfile.ZipFile(full) as z:
                        m = json.loads(z.read(MANIFEST_NAME).decode("utf-8"))
                except Exception:
                    continue
                if isinstance(m, dict) and m.get("id") == pid:
                    register(Package(read_zip_file(full, fn), fn))
                    return index[pid]
        fail(f"missing dependency: {pid} (not bundled with {root_pkg.id} "
             f"and no .vqe in {repo} provides it)")

    order = []
    seen = set()

    def visit(pid, constraint=None):
        pkg = index.get(pid) or lookup(pid)
        if constraint and not satisfies(pkg.version, constraint):
            fail(f"{root_pkg.id} needs {pid} {constraint}, found {pkg.version}")
        if pid in seen:
            return
        seen.add(pid)
        for dep in pkg.manifest["dependencies"]:
            dp = index.get(dep["id"]) or lookup(dep["id"])
            if not satisfies(dp.version, dep["version"]):
                fail(f"{pid} needs {dep['id']} {dep['version']}, found {dp.version}")
            visit(dep["id"])
        order.append(pid)

    visit(root_pkg.id)
    link_all = list(reversed(order))          # dependents first: link order
    packages = [pid for pid in link_all if index[pid].manifest["kind"] != "bundle"]

    out_abs = ensure_empty_target(out_dir)
    written = {}
    installed_assets = []

    def put(dest, data, source):
        if dest in written:
            if written[dest][0] != data:
                fail(f"resolve: conflict at {dest}: {written[dest][1]} vs {source}")
            return
        written[dest] = (data, source)

    for pid in order:
        pkg = index[pid]
        asset_map = {a["path"]: a["install"] for a in pkg.manifest["assets"]}
        for name, data in pkg.entries.items():
            if name in (MANIFEST_NAME, CHECKSUMS_NAME):
                continue
            if name.startswith("payload/"):
                continue                       # bundle members are already packages
            dest = asset_map.get(name, name)
            put(dest, data, f"{pid}:{name}")
            if name in asset_map:
                installed_assets.append(dest)

    for dest in sorted(written):
        full = os.path.join(out_abs, *dest.split("/"))
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "wb") as f:
            f.write(written[dest][0])

    include_dirs = []
    for pid in packages:
        for inc in index[pid].manifest["include_dirs"]:
            if inc not in include_dirs:
                include_dirs.append(inc)
    libs = []
    system = []
    for pid in packages:
        for lib in index[pid].manifest["libs"]:
            libs.append(lib["path"])
            for flag in lib.get("system", []):
                if flag not in system:
                    system.append(flag)

    meta = {
        "format": "vqe-resolve",
        "format_version": 1,
        "root": {"id": root_pkg.id, "version": root_pkg.version,
                 "kind": root_pkg.manifest["kind"]},
        "packages": [{"id": pid, "version": index[pid].version} for pid in packages],
        "include_dirs": include_dirs,
        "libs": libs,
        "system_libs": system,
        "assets": sorted(installed_assets),
    }
    lock = os.path.join(out_abs, LOCK_NAME)
    with open(lock, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(meta, indent=2) + "\n")
    meta["out"] = out_abs
    return meta


# ---------------------------------------------------------------------------
# pack
# ---------------------------------------------------------------------------

def check_ppm(path, expect_w, expect_h):
    raw = read_bytes(path)
    parts = raw.split(b"\n", 3)
    if len(parts) < 4 or parts[0] != b"P6":
        fail(f"{path}: not a binary PPM")
    try:
        w, h = map(int, parts[1].split())
    except ValueError:
        fail(f"{path}: bad PPM header")
    data = parts[3]
    if w != expect_w or h != expect_h or len(data) != w * h * 3:
        fail(f"{path}: expected {expect_w}x{expect_h} PPM, got {w}x{h} with {len(data)} bytes")
    colours = {data[i:i + 3] for i in range(0, len(data), 3)}
    amber = sum(1 for c in colours if c[0] > 200 and c[1] > 120 and c[2] < 140)
    if len(colours) <= 8 or amber < 1:
        fail(f"{path}: render looks blank ({len(colours)} colours, {amber} amber)")
    return w, h, len(colours), amber


def consumer_build(meta, out_dir, source, exe, env):
    cmd = ["gcc", "-std=c99", "-O2", f"-I{os.path.join(out_dir, 'include')}", source,
           "-Wl,--whole-archive"]
    cmd += [os.path.join(out_dir, *lib.split("/")) for lib in meta["libs"]]
    cmd += ["-Wl,--no-whole-archive"]
    cmd += meta["system_libs"]
    cmd += ["-o", exe]
    run(cmd, env=env)


def verify_consumers(version, env):
    print("verifying consumers from extracted packages (whole-archive links)...")
    tmp = tempfile.mkdtemp(prefix="vqe-check-")
    exe_suffix = ".exe" if os.name == "nt" else ""
    try:
        for key, smoke in (("engine", "vqe_smoke_engine.c"),
                           ("vqg", "vqe_smoke_vqg.c"),
                           ("qeaf", "vqe_smoke_qeaf.c")):
            pkg = os.path.join(DIST_DIR, f"vqgraphies-{key}-{version}.vqe")
            out = os.path.join(tmp, key)
            meta = resolve(pkg, out)
            exe = os.path.join(tmp, key + "_smoke" + exe_suffix)
            source = os.path.join(ROOT, "tools", "package", smoke)
            consumer_build(meta, out, source, exe, env)
            res = run([exe], env=env, cwd=out)
            line = res.stdout.strip().splitlines()[-1] if res.stdout.strip() else "ok"
            print(f"  ok  {meta['root']['id']}: {line}")

        # amber: build the example shipped inside the package itself
        pkg = os.path.join(DIST_DIR, f"vqgraphies-amber-{version}.vqe")
        out = os.path.join(tmp, "amber")
        meta = resolve(pkg, out)
        source = os.path.join(out, "examples", "demo.c")
        if not os.path.isfile(source):
            fail("amber package did not install examples/demo.c")
        exe = os.path.join(tmp, "amber_demo" + exe_suffix)
        consumer_build(meta, out, source, exe, env)
        ppm = os.path.join(out, "demo.ppm")
        run([exe, ppm], env=env, cwd=out)
        w, h, colours, amber = check_ppm(ppm, 420, 420)
        print(f"  ok  {meta['root']['id']}: packaged examples/demo.c -> "
              f"{w}x{h}, {colours} colours, {amber} amber tones")

        # suite bundle: smoke.c from the bundle, links every layer
        pkg = os.path.join(DIST_DIR, f"vqgraphies-{version}.vqe")
        out = os.path.join(tmp, "suite")
        meta = resolve(pkg, out)
        source = os.path.join(out, "examples", "smoke.c")
        if not os.path.isfile(source):
            fail("bundle did not install examples/smoke.c")
        exe = os.path.join(tmp, "suite_smoke" + exe_suffix)
        consumer_build(meta, out, source, exe, env)
        res = run([exe], env=env, cwd=out)
        line = res.stdout.strip().splitlines()[-1] if res.stdout.strip() else "ok"
        libs = " ".join(os.path.basename(l) for l in meta["libs"]) + " " + " ".join(meta["system_libs"])
        print(f"  ok  {meta['root']['id']} (bundle): bundled examples/smoke.c -> {line}")
        print(f"      link order: {libs}")
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def cmd_pack(args):
    env = toolchain_env()
    version = read_version()
    target = run(["gcc", "-dumpmachine"], env=env).stdout.strip()
    arch = arch_for(target)
    layers = layer_specs(version)
    os.makedirs(DIST_DIR, exist_ok=True)
    os.makedirs(BUILD_DIR, exist_ok=True)

    print(f"vqe pack: VQGraphies {version} for {arch} ({target})")
    for layer in layers:
        archive = build_layer(layer, env)
        entries = layer_entries(layer, version, arch, target, archive)
        path = os.path.join(DIST_DIR, layer["file"])
        write_vqe(path, entries)
        _, manifest = verify_file(path)
        libbytes = entries["lib/" + layer["lib"]]
        print(f"  {layer['key']:<7} {layer['id']:<28} {len(entries):>2} entries  "
              f"{len(libbytes) / 1024:7.1f} KiB lib  {len(manifest['components'])} components")

    bundle_file = f"vqgraphies-{version}.vqe"
    bundle_path = os.path.join(DIST_DIR, bundle_file)
    entries = bundle_entries(version, arch, target, layers)
    write_vqe(bundle_path, entries)
    _, manifest = verify_file(bundle_path)
    print(f"  {'suite':<7} {manifest['id']:<28} {len(entries):>2} entries  "
          f"{os.path.getsize(bundle_path) / 1024:7.1f} KiB zip  {len(manifest['members'])} members")

    print("verifying packages (manifest, checksums, declared paths)...")
    names = [layer["file"] for layer in layers] + [bundle_file]
    sums = []
    for name in names:
        path = os.path.join(DIST_DIR, name)
        _, manifest = verify_file(path)
        sums.append(f"{hashlib.sha256(read_bytes(path)).hexdigest()}  {name}")
        print(f"  ok  {name}: {manifest['id']} {manifest['version']} "
              f"({manifest['kind']}, {len(manifest['components'])} components)")
    with open(os.path.join(DIST_DIR, "SHA256SUMS.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(sums) + "\n")

    verify_consumers(version, env)

    print(f"done: {len(names)} packages in {os.path.relpath(DIST_DIR, ROOT)}")
    for name in names:
        print(f"  {os.path.join(os.path.relpath(DIST_DIR, ROOT), name)}  "
              f"{os.path.getsize(os.path.join(DIST_DIR, name)) / 1024:.1f} KiB")


# ---------------------------------------------------------------------------
# CLI commands
# ---------------------------------------------------------------------------

def cmd_list(args):
    entries, manifest = verify_file(args.package)
    print(f"Archive: {args.package}")
    print(f"  format:     {manifest['format']} {manifest['format_version']}")
    print(f"  id:         {manifest['id']}")
    print(f"  name:       {manifest['name']}")
    print(f"  version:    {manifest['version']}")
    print(f"  kind:       {manifest['kind']}")
    print(f"  target:     {manifest['target']} ({', '.join(manifest['architecture'])})")
    deps = ", ".join(f"{d['id']} {d['version']}" for d in manifest["dependencies"]) or "-"
    print(f"  depends:    {deps}")
    if manifest["components"]:
        names = ", ".join(c["name"] for c in manifest["components"])
        print(f"  components: {len(manifest['components'])} ({names})")
    if manifest.get("members"):
        print(f"  members:    " + ", ".join(m["id"] for m in manifest["members"]))
    if manifest["libs"]:
        print(f"  libs:       " + ", ".join(l["path"] for l in manifest["libs"]))
    print(f"  entries:    {len(entries)}")
    for name in sorted(entries):
        print(f"    {len(entries[name]):>9}  {name}")


def cmd_verify(args):
    for path in args.packages:
        entries, manifest = verify_file(path)
        print(f"ok {path}: {manifest['id']} {manifest['version']} "
              f"({manifest['kind']}, {len(entries)} entries, "
              f"{len(manifest['components'])} components)")


def cmd_extract(args):
    manifest = extract_package(args.package, args.dest)
    print(f"extracted {manifest['id']} {manifest['version']} -> {args.dest}")


def cmd_resolve(args):
    meta = resolve(args.package, args.dest, args.repo)
    out = meta["out"]
    root = meta["root"]
    print(f"resolved {root['id']} {root['version']} ({root['kind']}) -> {out}")
    for p in meta["packages"]:
        print(f"  package {p['id']} {p['version']}")
    inc = " ".join(f"-I{os.path.join(out, inc_dir)}" for inc_dir in meta["include_dirs"])
    libs = " ".join(os.path.join(out, *lib.split("/")) for lib in meta["libs"])
    sysflags = " ".join(meta["system_libs"])
    build = " ".join(x for x in ("gcc -std=c99 -O2", inc, "app.c", libs, sysflags, "-o app") if x)
    print(f"  build:  {build}")
    if meta["assets"]:
        print("  installed assets: " + ", ".join(meta["assets"]))


def main(argv=None):
    parser = argparse.ArgumentParser(
        prog="vqe",
        description="VQGraphies .vqe component packages (format 1).")
    sub = parser.add_subparsers(dest="cmd", required=True)

    p = sub.add_parser("pack", help="build every layer and write dist/vqe/*.vqe")
    p.set_defaults(func=cmd_pack)

    p = sub.add_parser("list", help="show manifest summary and entries of a .vqe")
    p.add_argument("package")
    p.set_defaults(func=cmd_list)

    p = sub.add_parser("verify", help="validate manifests, checksums and paths")
    p.add_argument("packages", nargs="+")
    p.set_defaults(func=cmd_verify)

    p = sub.add_parser("extract", help="unpack one .vqe into an empty directory")
    p.add_argument("package")
    p.add_argument("dest")
    p.set_defaults(func=cmd_extract)

    p = sub.add_parser("resolve", help="unpack a package and its dependencies into one tree")
    p.add_argument("package")
    p.add_argument("dest")
    p.add_argument("--repo", help="directory to search for dependency .vqe files "
                                  "(default: the directory of PACKAGE)")
    p.set_defaults(func=cmd_resolve)

    args = parser.parse_args(argv)
    try:
        args.func(args)
    except VqeError as e:
        print(f"vqe: error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
