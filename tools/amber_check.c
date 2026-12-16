/**
 * @file amber_check.c
 * @brief Behaviour checks for the AMBER component library.
 */

#include "amber/amber.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int checks;
static int fails;

static void check(bool ok, const char * what)
{
    checks++;
    if(!ok) {
        fails++;
        printf("  FAIL %s\n", what);
    }
}

static float chan(uint8_t c)
{
    float v = (float)c / 255.0f;
    return v <= 0.03928f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

static float lum(vqe_color_t c)
{
    return 0.2126f * chan(c.r) + 0.7152f * chan(c.g) + 0.0722f * chan(c.b);
}

static float ratio(vqe_color_t a, vqe_color_t b)
{
    float la = lum(a), lb = lum(b);
    if(la < lb) { float t = la; la = lb; lb = t; }
    return (la + 0.05f) / (lb + 0.05f);
}

static void tap_at(vqe_display_t * d, int32_t x, int32_t y)
{
    vqe_input_pointer(d, x, y, true);
    vqe_input_pointer(d, x, y, false);
}

static int taps;
static void on_tap(void * user) { (void)user; taps++; }

static int last_value = -1;
static int value_calls;
static void on_value(int32_t value, void * user)
{
    (void)user;
    last_value = value;
    value_calls++;
}

static void theme_checks(const amber_theme_t * t, const char * name)
{
    char buf[96];
#define TCHECK(cond, label) \
    do { snprintf(buf, sizeof(buf), "%s: %s", name, label); check(cond, buf); } while(0)
    float r;
    r = ratio(t->text, t->canvas);
    TCHECK(r >= 7.0f, "text on canvas is AAA");
    r = ratio(t->text, t->surface_hi);
    TCHECK(r >= 7.0f, "text on raised surface is AAA");
    r = ratio(t->muted, t->surface);
    TCHECK(r >= 4.5f, "muted ink on surface is AA");
    r = ratio(t->on_accent, t->accent);
    TCHECK(r >= 4.5f, "ink on the amber fill is AA");
    r = ratio(t->accent_ink, t->surface_hi);
    TCHECK(r >= 4.5f, "amber ink on a surface is AA");
    r = ratio(t->accent_ink, t->canvas);
    TCHECK(r >= 4.5f, "amber ink on the canvas is AA");
#undef TCHECK
}

int main(void)
{
    const int W = 420, H = 2200;
    static uint32_t fb[420 * 2200];
    vqe_display_t * disp = vqe_display_create(W, H, fb);

    /* ---- themes ---- */
    amber_theme_t dark = amber_theme_dark();
    amber_theme_t light = amber_theme_light();
    check(dark.dark && !light.dark, "dark and light presets are distinct");
    check(dark.accent.r == 0xf8 && dark.accent.g == 0xb8 && dark.accent.b == 0x48,
          "dark accent is #f8b848");
    check(light.accent.r == 0xf8 && light.canvas.r == 0xf8 && light.canvas.g == 0xe8,
          "light accent is amber on cream paper");
    theme_checks(&dark, "dark");
    theme_checks(&light, "light");

    amber_theme_use(&light);
    const amber_theme_t * cur = amber_theme();
    check(cur != NULL && !cur->dark && cur->canvas.r == light.canvas.r &&
          cur->canvas.g == light.canvas.g,
          "theme use selects the light theme");
    check(amber_font(15) != NULL, "theme font loads");
    check(amber_icon(NULL, AMBER_ICON_PLAY, 24, light.text) == NULL,
          "icon without a parent returns NULL");

    /* ---- page ---- */
    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = W;
    page->style.h = H;
    page->style.bg = light.canvas;
    page->style.bg_opa = 255;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 10);
    vqe_display_set_root(disp, page);

    /* 1 card */
    amber_card_t card = amber_card(page, 400, 200);
    check(card.root != NULL && card.body == card.root, "card root and body");
    check(card.root->style.gradient, "card paints a vertical gradient");
    check(card.root->style.radius == light.radius, "card radius follows theme");
    check(card.root->style.bg.r == light.surface_hi.r
          && card.root->style.bg2.r == light.surface.r,
          "card gradient runs surface_hi to surface");

    /* 2 ring */
    amber_ring_t ring = amber_ring(card.body, 160, 18, 70);
    check(ring.root != NULL && ring.track && ring.arc && ring.cap0 && ring.cap1,
          "ring nodes exist");
    check(ring.value == 70 && amber_ring_value(&ring) == 70, "ring keeps value");
    amber_ring_set(&ring, 140);
    check(ring.value == 100, "ring clamps high");
    amber_ring_set(&ring, -3);
    check(ring.value == 0, "ring clamps low");
    check(ring.arc->style.opa == 0, "ring hides the sweep at zero");
    check(ring.cap0->style.opa == 0 && ring.cap1->style.opa == 0,
          "ring hides caps at zero");
    amber_ring_set(&ring, 50);
    check(ring.arc->style.opa == 255, "ring shows the sweep again");
    check(ring.arc->style.gradient
          && ring.arc->style.bg.r == light.accent_hi.r
          && ring.arc->style.bg2.b == light.accent_lo.b,
          "ring sweep is an amber gradient");
    amber_ring_set_angles(&ring, -90, 270);
    check(ring.sweep == 270 && ring.start == -90, "ring angles stored");
    amber_ring_set(&ring, 100);
    check(ring.cap0->style.opa == 0 && ring.cap1->style.opa == 0,
          "full ring drops the round caps");
    amber_ring_set(&ring, 25);
    check(ring.cap0->style.opa == 255 && ring.cap1->style.opa == 255,
          "partial ring draws round caps");

    /* 3 rings */
    amber_rings_t rgs = amber_rings(page, 140, 60);
    check(rgs.root && rgs.dots && rgs.track && rgs.arc, "multi-ring nodes exist");
    amber_rings_set(&rgs, 0);
    check(rgs.value == 0 && rgs.arc->style.opa == 0, "multi-ring zero hides arc");
    amber_rings_set(&rgs, 88);
    check(rgs.value == 88 && rgs.arc->style.opa == 255, "multi-ring set works");

    /* 4 dial */
    amber_dial_t dial = amber_dial(page, 160, 55);
    check(dial.root && dial.ticks && dial.track && dial.arc, "dial nodes exist");
    check(dial.h > 60 && dial.h < 100, "dial height is about half its width");
    check(dial.root->style.h == dial.h, "dial root takes the computed height");
    amber_dial_set(&dial, 300);
    check(dial.value == 100, "dial clamps high");
    amber_dial_set(&dial, 0);
    check(dial.arc->style.opa == 0, "dial hides sweep at zero");
    amber_dial_set(&dial, 40);

    /* 5 bars */
    const int16_t bv[5] = { -36, -58, -80, 94, 100 };
    amber_bars_t bars = amber_bars(page, 150, 120, bv, 5);
    check(bars.root && bars.lit && bars.dim, "bars nodes exist");
    check(bars.n == 5 && bars.vals[0] == -36 && bars.vals[3] == 94,
          "bars copy values");
    amber_bars_set(&bars, bv, 40);
    check(bars.n == AMBER_BARS_MAX, "bars clamp the column count");
    amber_bars_set(&bars, bv, 5);
    check(bars.n == 5 && bars.vals[4] == 100, "bars set restores columns");
    check(bars.lit->style.gradient && bars.dim->style.gradient == false,
          "lit bars use a gradient, dim bars are flat");
    check(bars.dim->style.bg.r == light.track.r, "dim bars use the track colour");

    /* 6 trend */
    const int16_t tp[7] = { 16, 26, 22, 42, 38, 60, 76 };
    amber_trend_t tr = amber_trend(page, 180, 110, tp, 7, true);
    check(tr.root && tr.area && tr.line && tr.dot, "trend nodes exist");
    check(tr.n == 7 && tr.fill && tr.pts[6] == 76, "trend keeps points and fill");
    check(tr.area->style.opa > 0, "filled trend shows its area");
    amber_trend_set(&tr, tp, 1);
    check(tr.n == 1 && tr.area->style.opa == 0, "single-point trend hides area");
    amber_trend_set(&tr, tp, 7);
    check(tr.n == 7 && tr.area->style.opa > 0, "trend set restores the area");

    amber_trend_t tr2 = amber_trend(page, 180, 110, tp, 7, false);
    check(tr2.area->style.opa == 0 && tr2.line->style.opa == 255,
          "line-only trend hides the area");

    /* 7 slider */
    amber_slider_t sl = amber_slider(page, 320, 62);
    check(sl.root && sl.hit && sl.track && sl.fill && sl.halo && sl.knob,
          "slider nodes exist");
    check(amber_slider_value(&sl) == 62, "slider keeps initial value");
    amber_slider_set(&sl, 150);
    check(amber_slider_value(&sl) == 100, "slider clamps high");
    amber_slider_set(&sl, -8);
    check(amber_slider_value(&sl) == 0, "slider clamps low");
    check(sl.fill->style.opa == 0, "slider hides fill at zero");
    amber_slider_set(&sl, 62);
    check(sl.fill->style.opa == 255, "slider shows fill above zero");
    amber_slider_on_change(&sl, on_value, NULL);

    /* 8 meter */
    amber_meter_t mt = amber_meter(page, 320, 24, 50);
    check(mt.root && mt.track && mt.fill && mt.marker, "meter nodes exist");
    amber_meter_set(&mt, 0);
    check(mt.value == 0 && mt.fill->style.opa == 0 && mt.marker->style.opa == 0,
          "meter hides fill and marker at zero");
    amber_meter_set(&mt, 100);
    check(mt.fill->style.w == 314, "meter fill spans the inner width");
    amber_meter_set(&mt, 60);
    check(mt.fill->style.w > 100 && mt.fill->style.w < 314, "meter fill grows");
    check(mt.fill->style.bg_opa == 255 && mt.fill->style.gradient,
          "meter fill is a solid amber gradient");
    check(mt.marker->style.w > mt.h, "meter marker stands proud of the track");

    /* 9 toggle */
    amber_toggle_t tg_on = amber_toggle(page, true);
    amber_toggle_t tg_off = amber_toggle(page, false);
    check(tg_on.root && tg_on.halo && tg_on.face, "toggle nodes exist");
    check(amber_toggle_is_on(&tg_on) && !amber_toggle_is_on(&tg_off),
          "toggle starts in the requested state");
    check(tg_on.halo->style.opa == 255 && tg_off.halo->style.opa == 0,
          "lit toggle glows, dark toggle does not");
    check(tg_on.face->style.gradient && !tg_off.face->style.gradient,
          "lit toggle is a gradient, dark toggle is flat");
    amber_toggle_on_change(&tg_on, on_value, NULL);

    /* 10 pill */
    amber_pill_t p_out = amber_pill(page, "Later", AMBER_PILL_OUTLINE, 180, 44);
    amber_pill_t p_fill = amber_pill(page, "Save", AMBER_PILL_FILL, 180, 44);
    amber_pill_t p_glow = amber_pill(page, "Start", AMBER_PILL_GLOW, 180, 44);
    check(p_out.root && p_out.label && strcmp(p_out.label->text, "Later") == 0,
          "pill label is set");
    amber_pill_set_label(&p_out, "Back");
    check(strcmp(p_out.label->text, "Back") == 0, "pill label updates");
    check(p_out.halo->style.bg_opa == 0 && p_out.face->style.bg_opa == 0,
          "outline pill has no fill and no halo");
    check(p_out.face->style.border_w == 2, "outline pill strokes its rim");
    check(p_fill.face->style.bg_opa == 255 && p_fill.halo->style.bg_opa == 0,
          "fill pill is solid without a halo");
    check(p_glow.halo->style.bg_opa == light.glow_opa
          && p_glow.face->style.gradient,
          "glow pill carries a halo and a gradient");
    check(p_glow.label->style.text.r == light.on_accent.r,
          "pill ink on amber is the on-accent ink");
    amber_pill_on_tap(&p_fill, on_tap, NULL);

    /* 11 blob */
    amber_blob_t bl = amber_blob(page, 300, AMBER_ICON_HEART);
    check(bl.root && bl.face && bl.glyph && bl.track, "blob nodes exist");
    check(bl.face->style.w == 40 && bl.track->style.w == 300 - 60,
          "blob face and track have their sizes");
    check(bl.face->style.gradient && bl.face->style.radius == 20,
          "blob face is an amber disc");

    /* 12 tile */
    amber_tile_t tl_solid = amber_tile(page, 64, AMBER_ICON_HEART,
                                       AMBER_TILE_SOLID);
    amber_tile_t tl_out = amber_tile(page, 64, AMBER_ICON_PLAY,
                                     AMBER_TILE_OUTLINE);
    amber_tile_t tl_rim = amber_tile(page, 64, AMBER_ICON_PLAY, AMBER_TILE_RIM);
    amber_tile_t tl_round = amber_tile(page, 64, AMBER_ICON_HEART,
                                       AMBER_TILE_ROUND);
    amber_tile_t tl_ro = amber_tile(page, 64, AMBER_ICON_RECORD,
                                    AMBER_TILE_ROUND_OUTLINE);
    check(tl_solid.root && tl_solid.glyph && tl_out.glyph && tl_rim.glyph
          && tl_round.glyph && tl_ro.glyph, "tile nodes and glyphs exist");
    check(tl_solid.halo->style.bg_opa > 0 && tl_out.halo->style.bg_opa == 0,
          "solid tile glows, outline tile does not");
    check(tl_rim.face->style.border_w == 3, "rim tile has a thick amber rim");
    check(tl_round.face->style.radius == 32 && tl_ro.face->style.radius == 32,
          "round tiles use a full radius");
    check(tl_solid.face->style.gradient && !tl_out.face->style.gradient,
          "solid tile is a gradient, outline tile is flat");
    amber_tile_on_tap(&tl_rim, on_tap, NULL);

    /* 13 row */
    amber_row_t rw = amber_row(page, 380, "Morning walk", "4.2 km", "312");
    check(rw.root && rw.lead && rw.title && rw.detail && rw.trail,
          "row nodes exist");
    check(strcmp(rw.title->text, "Morning walk") == 0
          && strcmp(rw.detail->text, "4.2 km") == 0
          && strcmp(rw.trail->text, "312") == 0,
          "row texts are set");
    check(rw.lead->style.gradient, "row lead is an amber pill");
    amber_row_t rw2 = amber_row(page, 380, "Title only", NULL, NULL);
    check(rw2.detail == NULL && rw2.trail == NULL,
          "row omits missing detail and value");

    /* 14 icon */
    for(int i = AMBER_ICON_DOT; i < AMBER_ICON_COUNT; i++) {
        vqe_node_t * ic = amber_icon(page, (amber_icon_t)i, 24, light.text);
        char label[64];
        snprintf(label, sizeof(label), "icon %d builds at 24 px", i);
        check(ic != NULL && ic->kind == VQE_NODE_PATH
              && ic->style.w == 24 && ic->style.h == 24, label);
    }
    check(amber_icon(page, AMBER_ICON_NONE, 24, light.text) == NULL,
          "icon NONE returns NULL");
    check(amber_icon(page, AMBER_ICON_PLAY, 0, light.text) == NULL,
          "icon rejects zero pixels");

    /* ---- layout and pointer ---- */
    vqe_display_refresh(disp);

    /* slider geometry: knob follows the value */
    amber_slider_set(&sl, 20);
    vqe_display_refresh(disp);
    int32_t kx20 = sl.knob->x;
    amber_slider_set(&sl, 80);
    vqe_display_refresh(disp);
    int32_t kx80 = sl.knob->x;
    check(kx80 > kx20 + 150 && kx80 < kx20 + 180,
          "slider knob travels the track with its value");
    check(sl.fill->w > sl.track->w / 2, "slider fill follows the knob");

    /* drag the hidden slider with pointer input */
    int32_t sx = sl.hit->x;
    int32_t sy = sl.hit->y + 24;
    int32_t sw = sl.hit->w;
    value_calls = 0;
    vqe_input_pointer(disp, sx + 4, sy, true);
    check(value_calls == 1 && last_value <= 3, "slider press sets a low value");
    vqe_input_move(disp, sx + sw / 2, sy);
    vqe_display_refresh(disp);
    int32_t half = last_value;
    check(half > 42 && half < 58, "slider drag to the middle reads about 50");
    vqe_input_move(disp, sx + sw - 1, sy);
    check(last_value == 100, "slider drag to the end reads 100");
    vqe_input_pointer(disp, sx + sw - 1, sy, false);
    vqe_display_refresh(disp);
    check(sl.knob->x + sl.knob->w <= sl.root->x + sl.root->w + 1,
          "knob stays inside the root at 100");

    /* toggle tap */
    value_calls = 0;
    last_value = -1;
    int32_t tx = tg_on.root->x + 28;
    int32_t ty = tg_on.root->y + 28;
    tap_at(disp, tx, ty);
    check(!amber_toggle_is_on(&tg_on), "tapping a lit toggle turns it off");
    check(value_calls == 1 && last_value == 0, "toggle reports off");
    vqe_display_refresh(disp);
    check(tg_on.halo->style.opa == 0 && !tg_on.face->style.gradient,
          "toggle repaints off after the tap");
    tap_at(disp, tx, ty);
    check(amber_toggle_is_on(&tg_on) && value_calls == 2 && last_value == 1,
          "tapping again turns it back on");
    amber_toggle_set(&tg_off, true);
    check(amber_toggle_is_on(&tg_off), "toggle set turns on");

    /* pill tap */
    taps = 0;
    tap_at(disp, p_fill.root->x + 40, p_fill.root->y + 22);
    check(taps == 1, "pill tap fires");

    /* tile tap */
    taps = 0;
    tap_at(disp, tl_rim.root->x + 20, tl_rim.root->y + 20);
    check(taps == 1, "tile tap fires");

    /* meter bounds */
    vqe_display_refresh(disp);
    check(mt.marker->x >= mt.root->x && mt.marker->x + mt.marker->w
          <= mt.root->x + mt.root->w,
          "meter marker stays inside the track");

    /* card is filled with its surface colour on screen */
    vqe_node_t * corner = NULL;
    (void)corner;
    check((fb[(card.root->y + 2) * W + card.root->x + 2] >> 16 & 255) >= 0xf0,
          "light canvas is bright");

    /* ---- pixel proof: bars ---- */
    vqe_node_t * px_page = vqe_node_new(NULL);
    px_page->style.w = 200;
    px_page->style.h = 200;
    px_page->style.bg = light.canvas;
    px_page->style.bg_opa = 255;
    vqe_display_set_root(disp, px_page);
    const int16_t pv[2] = { -50, 100 };
    amber_bars_t pb = amber_bars(px_page, 100, 100, pv, 2);
    // place at (20, 20) absolutely
    vqe_node_set_pos(pb.root, 20, 20);
    vqe_display_refresh(disp);
    uint32_t lit_top = fb[30 * W + 95];
    uint32_t dim_mid = fb[100 * W + 45];
    uint32_t canvas_px = fb[150 * W + 150];
    check(((lit_top >> 16) & 255) > 200 && ((lit_top >> 8) & 255) > 140
          && (lit_top & 255) < 140, "lit bar is amber at the top");
    check(dim_mid == 0xe2d1be, "dim bar is the track colour");
    check(canvas_px == 0xf8e8d8, "canvas shows through around the bars");
    uint32_t lit_low = fb[110 * W + 95];
    check(((lit_low >> 16) & 255) < ((lit_top >> 16) & 255)
          && (lit_low & 255) < (lit_top & 255),
          "lit bar darkens toward the bottom (gradient)");

    /* ---- pixel proof: meter fill ---- */
    amber_meter_t pm = amber_meter(px_page, 160, 24, 100);
    vqe_node_set_pos(pm.root, 20, 130);
    vqe_display_refresh(disp);
    uint32_t fill_px = fb[143 * W + 80];
    check(((fill_px >> 16) & 255) > 200 && ((fill_px >> 8) & 255) > 130
          && (fill_px & 255) < 160,
          "meter fill paints amber inside the track");
    check(fb[143 * W + 150] != 0 && fb[190 * W + 80] == 0xf8e8d8,
          "meter keeps its bounds on the canvas");

    /* ---- theme switch ---- */
    amber_theme_use(&dark);
    check(amber_theme()->dark, "dark theme is active");
    amber_bars_t db = amber_bars(px_page, 100, 100, pv, 2);
    check(db.dim->style.bg.r == dark.track.r
          && db.lit->style.bg.r == dark.accent_hi.r,
          "components created after a theme switch use the new colours");

    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
