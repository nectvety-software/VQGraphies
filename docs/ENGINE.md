# VQE — the standalone engine

VQE is the small UI engine under VQGraphies. It lives in
`engine/` and still builds on its own:

```bash
./build.sh engine-demo     # build/engine_demo -> out/vqe-light.png, out/vqe-dark.png
```

The demo links `engine/`, `tools/engine_demo.c`, `tools/png_write.c`, zlib and
libm. Drawn output: `out/vqe-light.png` and
`out/vqe-dark.png`.

**Status:** VQE is the engine the library runs on. The library's tests and
image tools link it. The small demo below still builds
on its own (11 checks: layout, timer, switch, slider, button) and is a quick
way to check the engine alone. See the removal notes for the port record.

## Files

| File | Contents |
|------|----------|
| `engine/vqe.h` | public engine API |
| `engine/vqe_internal.h` | canvas and font helpers shared by the sources |
| `engine/vqe.c` | colours, styles, node tree, widgets, flex layout, hit test |
| `engine/vqe_draw.c` | rounded rects, borders, shadows, circles, lines, arcs, text, node draw walk |
| `engine/vqe_font.c` | TrueType loading through stb_truetype, glyph cache, wrapping |
| `engine/vqe_display.c` | framebuffer display, redraw, timers, pointer input |
| `engine/fonts/` | Montserrat TTF and its notice |
| `engine/vendor/stb_truetype.h` | font rasteriser (public domain / MIT) |

## Node tree

```c
vqe_node_t * root = vqe_node_new(NULL);
vqe_node_t * card = vqe_node_new(root);
vqe_node_t * title = vqe_label(card, "Throughput", title_font, ink);
```

- `vqe_node_new(parent)` appends to the parent. NULL makes a root.
- `vqe_node_delete` removes a node and all children.
- Children are drawn in order. The last child is on top and wins hit testing.
- Coordinates (`x`, `y`, `w`, `h`) are absolute and inclusive, and are written
  by `vqe_layout`.

## Style

`vqe_style_t` holds only paint values and box metrics:

- fill (`bg`, `bg_opa`), border (`border`, `border_opa`, `border_w`), `radius`;
- shadow (`shadow_w`, `shadow_dy`, `shadow_opa`);
- padding and margins;
- text colour, alignment, wrapping, letter and line spacing;
- fixed width/height or `VQE_SIZE_CONTENT`, percent width/height, `grow`;
- `min_w` / `min_h`, subtree `opa`;
- `bg` -> `bg2` vertical `gradient`;
- border sides (top, bottom, left, right);
- `VQE_FLAG_CLIP` clips children to the rounded outline;
- widget colours: `accent`, `track`, `knob`.

`active_style` chooses `style_checked`, `style_pressed` or `style` for drawing.
A pressed style with `bg_opa == 0` falls back to the normal style.

## Layout

`vqe_layout(root, w, h)` places the tree in one pass:

1. Each child gets a width: percent of the parent content box, fixed, or
   natural content size.
2. Natural height follows from the kind: text lines, widget height, or the
   sum (column) / maximum (row) of the children.
3. Rows and columns honour `gap`, padding and margins.
4. `grow` children share the free space along the main axis.
5. Main alignment handles `START`, `CENTER`, `END` and `BETWEEN`. Cross
   alignment handles `START`, `CENTER`, `END` and `STRETCH`.
6. A node with `VQE_FLAG_SCROLL` clamps `scroll_y` to its content height.
   Drawing and hit testing apply the scroll offset.

Limits: percent *height* needs a parent with a definite height; a content-sized
parent cannot resolve it. There is no wrapping of flex lines.

## Drawing

`vqe__draw_node` walks the tree. For each node it draws, in order:

1. shadow (two expanded rounded rects, not a real blur);
2. fill;
3. border ring (outer coverage minus inner coverage);
4. the widget body;
5. children, clipped to the node's content box.

The renderer blends XRGB8888 pixels. Rounded corners and circles are
anti-aliased from the distance to the corner centre. There is no clip to the
rounded outline itself: children clip to the content rectangle.

## Text

- `vqe_font_open(path, px)` loads and caches a TrueType font. Cache size is 8
  entries.
- Glyphs are rasterised once into 8-bit alpha bitmaps. `vqe_font_close_all`
  frees them.
- Text is ASCII (bytes 32..126) for now; other bytes draw `?`.
- Wrapping is greedy by spaces; a word wider than the box is split by
  characters. Newlines start a new line.
- No kerning, no shaping, no RTL.

## Widgets

| Widget | Constructor | Behaviour |
|--------|-------------|-----------|
| label | `vqe_label` | text in the content box; wraps when `style.wrap` is set |
| textarea | `vqe_textarea` | field with placeholder, mask and caret; `VQE_FLAG_MULTILINE` wraps and accepts Enter |
| picker | `vqe_picker` | option field; a tap opens a popup list under the display root, capped to the screen and drag-scrollable |
| bar | `vqe_bar` | track plus accent fill, `value`/`min`/`max` |
| slider | `vqe_slider` | track, fill, knob; drag changes the value |
| switch | `vqe_switch` | pill track, knob; press toggles `CHECKED` |
| checkbox | `vqe_checkbox` | 20 px box, check mark, caption |
| arc | `vqe_arc` | 270° gauge from 135° |
| chart | `vqe_chart` | grid plus a line through `points[]` |
| path | `vqe_path_node` | SVG-style fill/stroke shape on `vqe_path_t` |
| button | `vqe_button` | padded surface with a centred label child |

Not yet: table, image, video, submenus.

## Display

```c
uint32_t fb[720 * 1280];
vqe_display_t * d = vqe_display_create(720, 1280, fb);
vqe_display_set_root(d, root);
vqe_display_refresh(d);          /* layout + draw into fb */
```

`vqe_display_set_flush` installs a callback that receives the whole frame.
There is no partial redraw yet: every refresh paints all pixels.

## Timers

```c
int32_t id = vqe_timer_add(100, on_tick, user);   /* repeating */
vqe_tick(ms);
vqe_timer_cancel(id);
```

16 slots, no priorities, no one-shot flag. `vqe_time()` returns the virtual
milliseconds fed to `vqe_tick`.

## Animation

```c
vqe_anim_fade(node, 255, 200);     /* subtree opacity, eased */
vqe_anim_scroll(node, 0, 180);     /* scroll_y */
```

16 slots. Values advance in `vqe_tick` and at the start of
`vqe_display_refresh`. An animation stops when its node is deleted. There is
no keyframe or colour animation.

## Input

`vqe_input_pointer(d, x, y, down)` and `vqe_input_move(d, x, y)`.

- Hit testing walks children backwards. A node with `VQE_FLAG_CLICKABLE`, a
  slider, a switch or a checkbox can be hit.
- Press on a switch or checkbox toggles `CHECKED` and calls `on_change`.
- Press or move on a slider maps the pointer x to the value and calls
  `on_change`.
- Press on a text area focuses it; `vqe_input_key(d, ch)` inserts at the caret
  and `vqe_input_backspace(d)` deletes before it. `vqe_input_cursor(d, delta)`
  moves the caret; `vqe_input_blur(d)` drops focus.
- Press on a picker opens a popup list. Tap a row to select; an outside tap
  closes it. Drag inside the list to scroll when it is taller than the cap.
- Press on a clickable node sets `PRESSED`; releasing over the same node calls
  `on_tap`.
- `vqe_input_focus_next` / `_prev` (Tab) walk every clickable node and fields;
  `vqe_input_focus_activate` (Enter) taps or toggles the focused node. There is
  no multi-touch.

## Ownership

- The application owns nodes and deletes the root with `vqe_node_delete`.
- The display does not delete the root.
- Fonts stay in the process-wide cache until `vqe_font_close_all`.
- Input keeps one pressed-node pointer. Clear it by releasing.

## Mapping VQGraphies onto VQE

The engine was built for the existing vocabulary, so the port is mostly
mechanical:

| VQGraphies | VQE |
|------------|-----|
| `vqg_node_t` | `vqe_node_t` |
| `vqg_node_surface` | style fill + radius + shadow |
| `vqg_node_column/row` | `vqe_node_set_flow` |
| `vqg_paint_*` | writes `vqe_style_t` fields |
| `vqg_skin_wear` | swap palette, replay styles |
| `vqg_textbox` | `vqe_textarea` + `vqe_input_key` |
| `vqg_picker` | `vqe_picker` (cycles; no popup) |
| fonts | `vqe_font_open` |
| labels, bars, sliders, switches, checkboxes, arcs, charts | VQE widgets of the same names |

Missing for full parity: popup list, multi-line editor, animations (screen
fade), keyboard traversal, opacity groups, clip to a rounded shape, gradients,
and the chart/arc detail the kits use. These are engine features to add later.
