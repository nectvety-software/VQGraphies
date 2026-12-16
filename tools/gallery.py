"""Build out/gallery.html: a contact sheet of every rendered skin.

Four scenes are rendered for each skin:

  <skin>.png             the dashboard (kits: header, stats, gauge, chart)
  components-<skin>.png  the component catalogue (vqg_view.h: cards, lists,
                         buttons, text boxes, pickers, toggles, checks, sliders,
                         badges, avatars)
  chrome-<skin>.png      the three chrome bars stacked into a frame
  app-<skin>.png         the file manager, on a real 390x844 frame at 1:1

All come out of the real engine — shot.c for the first three, fileapp.c for the
last — so what the gallery shows is what the library drew, not a mock-up.
The QEAF and AMBER sheets come from tools/qeaf_showcase.c and
tools/amber_showcase.c.
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "out"

SKINS = ["aurora", "ember", "graphite", "paper", "terminal", "glass",
         "material", "material-night"]

HEAD = """<!doctype html><html lang=en><head><meta charset=utf-8>
<title>VQGraphies gallery</title>
<style>
  :root{color-scheme:dark}
  body{background:#0e1116;color:#e8eaf0;font:14px/1.55 ui-sans-serif,system-ui,-apple-system,sans-serif;margin:0;padding:34px 30px 56px}
  h1{font-size:19px;margin:0 0 6px;font-weight:600;letter-spacing:.01em}
  h2{font-size:13px;margin:34px 0 10px;font-weight:600;letter-spacing:.10em;text-transform:uppercase;color:#7f8899}
  p.s{margin:0 0 22px;color:#8b93a3;font-size:13px}
  .grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(290px,1fr));gap:18px;align-items:start}
  .pair{display:grid;grid-template-columns:1fr 1fr;gap:18px;margin-top:6px}
  .phones{display:grid;grid-template-columns:repeat(auto-fit,minmax(186px,1fr));gap:18px;align-items:start;max-width:1260px}
  figure{margin:0;background:#161a21;border:1px solid #242934;border-radius:14px;overflow:hidden}
  img{display:block;width:100%;height:auto}
  figcaption{padding:9px 13px;font-size:12px;color:#98a0b0;border-top:1px solid #242934;letter-spacing:.02em}
  figcaption b{color:#cdd4e2;font-weight:600}
  code{background:#1d2230;padding:1px 5px;border-radius:4px;font-size:12px}
</style></head><body>
<h1>VQGraphies &mdash; eight skins, one layout description</h1>
<p class=s>Rendered headlessly by the VQE engine at 720&times;1280 with <code>tools/shot.c</code>. The same code runs for every panel; only the worn skin differs. <code>glass</code> is the odd one out: its raised surfaces sample a blurred backdrop, which <code>shot.c</code> supplies through <code>vqe_display_set_backdrop</code> so the panes have something to refract.</p>
"""

MID = """<h2>Component catalogue &mdash; <code>vqg_view.h</code></h2>
<p class=s>Every control the component layer builds: cards, list rows, buttons in all three variants, text boxes (valid, masked, invalid), pickers, toggles, check rows, sliders, badges and avatars. Pages taller than the display are scrolled and stitched, so nothing is cropped.</p>
<div class=grid>
"""

TAIL = """<h2>Screen chrome &mdash; <code>vqg_kit.h</code></h2>
<p class=s>Status strip, top app bar and bottom navigation, each taking its height from the skin's frame: <code>BAR_STATUS</code> 24, <code>BAR_TOP</code> 52&ndash;64, <code>BAR_BOTTOM</code> 64&ndash;80, with side padding at <code>MARGIN</code>. The bars are three separate components so a screen can drop any of them.</p>
<div class=grid>{chrome}</div>
<h2>Application screen &mdash; a file manager</h2>
<p class=s>One screen built from the public API only, on a real 390&times;844 frame at 1:1 &mdash; the PNG <em>is</em> the frame, so any measurement on it is the dp value. Status 24 + top bar + body + nav = 844 exactly, in every skin. The specification a designer would rebuild from is <code>docs/DESIGN-FILEAPP.md</code>.</p>
<div class=phones>{apps}</div>
<h2>Live re-skin</h2>
<p class=s>A single live tree; the only call between these two frames is <code>vqg_skin_wear(&quot;terminal&quot;)</code>. Node count and every pointer are unchanged &mdash; the recorded paint intents are simply replayed against a new palette.</p>
<div class=pair>{pair}</div>
</body></html>
"""


def data_uri(name: str) -> str:
    raw = (OUT / f"{name}.png").read_bytes()
    return "data:image/png;base64," + base64.b64encode(raw).decode("ascii")


def figure(name: str, caption: str) -> str:
    return (
        f'<figure><img src="{data_uri(name)}" alt="{caption}">'
        f"<figcaption>{caption}</figcaption></figure>"
    )


def missing(name: str) -> bool:
    return not (OUT / f"{name}.png").exists()


parts = [HEAD, "<div class=grid>"]
for skin in SKINS:
    parts.append(figure(skin, f"<b>{skin}</b> &mdash; dashboard"))
parts.append("</div>")
parts.append(MID)

for skin in SKINS:
    page = f"components-{skin}"
    if missing(page):
        continue
    parts.append(figure(page, f"<b>{skin}</b> &mdash; components"))

parts.append("</div>")
parts.append("""<h2>QEAFIVELS component library</h2>
<p class=s>18 reusable components with light and dark themes, three sizes and five
states. Rendered by <code>tools/qeaf_showcase.c</code>; see <code>docs/QEAF.md</code>.</p>
<div class=grid>""")
for name, cap in (("qeaf-light", "light theme"),
                  ("qeaf-dark", "dark theme"),
                  ("qeaf-dialog", "dialog overlay"),
                  ("qeaf-sheet", "bottom sheet overlay"),
                  ("qeaf-menu", "context menu overlay"),
                  ("qeaf-rust", "page built from Rust")):
    if not missing(name):
        parts.append(figure(name, f"<b>QEAF</b> &mdash; {cap}"))

parts.append("""</div>
<h2>AMBER component library</h2>
<p class=s>14 instrument-style components in a dark charcoal and a light cream theme:
ring gauges, dotted multi-rings, ticked dials, rounded bar columns, area trends,
glowing sliders, meters, squircle toggles, pills, icon tiles, rows and vector
glyphs. Rendered by <code>tools/amber_showcase.c</code>; see
<code>docs/AMBER.md</code>.</p>
<div class=grid>""")
for name, cap in (("amber-dark", "dark theme &mdash; charcoal sheet"),
                  ("amber-light", "light theme &mdash; cream sheet")):
    if not missing(name):
        parts.append(figure(name, f"<b>AMBER</b> &mdash; {cap}"))
parts.append("</div>")

app_figs = []
for skin in SKINS:
    page = f"app-{skin}"
    if missing(page):
        continue
    app_figs.append(figure(page, f"<b>{skin}</b> &mdash; Files"))

chrome_figs = []
for skin in SKINS:
    page = f"chrome-{skin}"
    if missing(page):
        continue
    chrome_figs.append(figure(page, f"<b>{skin}</b> &mdash; chrome"))

parts.append(TAIL.format(
    apps="".join(app_figs),
    chrome="".join(chrome_figs),
    pair=figure("before_switch", "<b>before</b> &mdash; aurora")
    + figure("after_switch", "<b>after</b> &mdash; terminal"),
))

(OUT / "gallery.html").write_text("".join(parts), encoding="utf-8")
size = (OUT / "gallery.html").stat().st_size
print(f"wrote out/gallery.html ({size // 1024} KB)")
