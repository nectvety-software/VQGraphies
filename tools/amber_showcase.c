/**
 * @file amber_showcase.c
 * @brief Renders the AMBER component library in its dark and light themes.
 *
 *   out/amber-dark.png    charcoal canvas, amber instruments on cards
 *   out/amber-light.png   cream paper, ruled specimen sections
 */

#include "amber/amber.h"
#include "vqe.h"
#include "png_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================================================================
 * PLUMBING
 *===========================================================================*/

static void save(const char * path, uint32_t * fb, int w, int h)
{
    uint8_t * rgb = (uint8_t *)malloc((size_t)w * h * 3);
    if(!rgb) return;
    for(int i = 0; i < w * h; i++) {
        rgb[i * 3 + 0] = (uint8_t)(fb[i] >> 16);
        rgb[i * 3 + 1] = (uint8_t)(fb[i] >> 8);
        rgb[i * 3 + 2] = (uint8_t)(fb[i]);
    }
    png_write_rgb(path, rgb, w, h);
    free(rgb);
}

static vqe_node_t * new_page(int w, int h, int pad, int gap)
{
    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = w;
    page->style.h = h;
    page->style.bg = amber_theme()->canvas;
    page->style.bg_opa = 255;
    page->style.pad_top = page->style.pad_right = (int16_t)pad;
    page->style.pad_bottom = page->style.pad_left = (int16_t)pad;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_START, (int16_t)gap);
    return page;
}

static vqe_node_t * rowbox(vqe_node_t * parent, int32_t gap, vqe_align_t main,
                           vqe_align_t cross, int32_t w)
{
    vqe_node_t * r = vqe_node_new(parent);
    vqe_node_set_flow(r, VQE_FLOW_ROW, main, cross, (int16_t)gap);
    if(w > 0) r->style.w = w;
    return r;
}

static vqe_node_t * colbox(vqe_node_t * parent, int32_t gap, int32_t w)
{
    vqe_node_t * c = vqe_node_new(parent);
    vqe_node_set_flow(c, VQE_FLOW_COLUMN, VQE_ALIGN_CENTER,
                      VQE_ALIGN_CENTER, (int16_t)gap);
    if(w > 0) c->style.w = w;
    return c;
}

static vqe_node_t * caption(vqe_node_t * parent, const char * text)
{
    vqe_node_t * l = vqe_label(parent, text, amber_font(11),
                               amber_theme()->muted);
    if(l) {
        l->style.wrap = false;
        l->style.letter_space = 1;
    }
    return l;
}

static void rule(vqe_node_t * page, int32_t w)
{
    vqe_node_t * n = vqe_node_new(page);
    n->style.w = w;
    n->style.h = 2;
    n->style.radius = 1;
    n->style.bg = vqe_mix(amber_theme()->border, amber_theme()->accent, 70);
    n->style.bg_opa = 255;
}

/*============================================================================
 * DARK SHEET
 *===========================================================================*/

static void build_dark(vqe_node_t * page)
{
    const amber_theme_t * t = amber_theme();
    const int32_t W = 704;
    const int32_t C = 222;       /* card column */
    const int32_t CW = 186;      /* card content width */
    const int32_t G = 19;        /* column gap */

    /* header */
    vqe_node_t * head = rowbox(page, 0, VQE_ALIGN_BETWEEN, VQE_ALIGN_CENTER, W);
    vqe_node_t * title = vqe_label(head, "AMBER", amber_font(22), t->text);
    title->style.wrap = false;
    title->style.letter_space = 2;
    vqe_node_t * sub = vqe_label(head, "dark theme  -  charcoal and amber",
                                 amber_font(12), t->muted);
    sub->style.wrap = false;

    /* ---- gauges ---- */
    caption(page, "GAUGES");
    vqe_node_t * r1 = rowbox(page, G, VQE_ALIGN_START, VQE_ALIGN_START, W);
    amber_card_t c1 = amber_card(r1, C, C);
    amber_ring_t ring1 = amber_ring(c1.body, 168, 20, 72);
    (void)ring1;
    amber_card_t c2 = amber_card(r1, C, C);
    amber_ring_t ring2 = amber_ring(c2.body, 168, 20, 31);
    amber_ring_set_angles(&ring2, -90, 300);
    amber_card_t c3 = amber_card(r1, C, C);
    amber_rings_t rgs = amber_rings(c3.body, 168, 64);
    (void)rgs;

    /* ---- charts ---- */
    caption(page, "BARS AND TRENDS");
    vqe_node_t * r2 = rowbox(page, G, VQE_ALIGN_START, VQE_ALIGN_START, W);
    amber_card_t b1 = amber_card(r2, C, 240);
    const int16_t bv[5] = { -36, -58, -80, 94, 100 };
    amber_bars_t bars = amber_bars(b1.body, 160, 150, bv, 5);
    (void)bars;
    amber_meter_t bm = amber_meter(b1.body, 160, 18, 58);
    (void)bm;

    amber_card_t b2 = amber_card(r2, C, 240);
    const int16_t tp1[7] = { 16, 26, 22, 42, 38, 60, 76 };
    amber_trend_t tr1 = amber_trend(b2.body, CW, 140, tp1, 7, true);
    (void)tr1;
    caption(b2.body, "AREA FILL");

    amber_card_t b3 = amber_card(r2, C, 240);
    const int16_t tp2[7] = { 10, 18, 30, 28, 48, 64, 92 };
    amber_trend_t tr2 = amber_trend(b3.body, CW, 140, tp2, 7, false);
    (void)tr2;
    caption(b3.body, "LINE ONLY");

    /* ---- dials and knobs ---- */
    caption(page, "DIALS AND KNOBS");
    vqe_node_t * r3 = rowbox(page, G, VQE_ALIGN_START, VQE_ALIGN_START, W);
    amber_card_t d1 = amber_card(r3, C, 168);
    amber_dial_t dial = amber_dial(d1.body, CW, 68);
    (void)dial;

    amber_card_t d2 = amber_card(r3, C, 168);
    vqe_node_t * tw = rowbox(d2.body, 16, VQE_ALIGN_CENTER, VQE_ALIGN_CENTER, CW);
    amber_toggle_t tg1 = amber_toggle(tw, true);
    amber_toggle_t tg2 = amber_toggle(tw, false);
    (void)tg1; (void)tg2;

    amber_card_t d3 = amber_card(r3, C, 168);
    amber_blob_t bl1 = amber_blob(d3.body, CW, AMBER_ICON_PLAY);
    amber_blob_t bl2 = amber_blob(d3.body, CW, AMBER_ICON_HEART);
    (void)bl1; (void)bl2;

    /* ---- controls ---- */
    caption(page, "SLIDERS, METERS AND PILLS");
    vqe_node_t * r4 = rowbox(page, G, VQE_ALIGN_START, VQE_ALIGN_START, W);
    amber_card_t s1 = amber_card(r4, C, 180);
    amber_slider_t sl1 = amber_slider(s1.body, CW, 62);
    amber_slider_t sl2 = amber_slider(s1.body, CW, 90);
    (void)sl1; (void)sl2;

    amber_card_t m1 = amber_card(r4, C, 180);
    amber_meter_t mt1 = amber_meter(m1.body, CW, 30, 62);
    amber_meter_t mt2 = amber_meter(m1.body, CW, 22, 88);
    amber_meter_t mt3 = amber_meter(m1.body, CW, 14, 38);
    (void)mt1; (void)mt2; (void)mt3;

    amber_card_t p1 = amber_card(r4, C, 180);
    amber_pill_t pl1 = amber_pill(p1.body, "OUTLINE", AMBER_PILL_OUTLINE,
                                  CW - 40, 40);
    amber_pill_t pl2 = amber_pill(p1.body, "FILL", AMBER_PILL_FILL,
                                  CW - 40, 40);
    amber_pill_t pl3 = amber_pill(p1.body, "GLOW", AMBER_PILL_GLOW,
                                  CW - 40, 40);
    (void)pl1; (void)pl2; (void)pl3;

    /* ---- tiles and icons ---- */
    caption(page, "TILES, ICONS AND ROWS");
    vqe_node_t * r5 = rowbox(page, G, VQE_ALIGN_START, VQE_ALIGN_START, W);

    amber_card_t t1 = amber_card(r5, C, 232);
    vqe_node_t * trow1 = rowbox(t1.body, 16, VQE_ALIGN_CENTER,
                                VQE_ALIGN_CENTER, CW);
    amber_tile_t tl1 = amber_tile(trow1, 64, AMBER_ICON_HEART, AMBER_TILE_SOLID);
    amber_tile_t tl2 = amber_tile(trow1, 64, AMBER_ICON_RECORD,
                                  AMBER_TILE_ROUND_OUTLINE);
    (void)tl1; (void)tl2;
    vqe_node_t * trow2 = rowbox(t1.body, 16, VQE_ALIGN_CENTER,
                                VQE_ALIGN_CENTER, CW);
    amber_tile_t tl3 = amber_tile(trow2, 64, AMBER_ICON_PLAY, AMBER_TILE_RIM);
    amber_tile_t tl4 = amber_tile(trow2, 64, AMBER_ICON_BUBBLE,
                                  AMBER_TILE_OUTLINE);
    (void)tl3; (void)tl4;

    amber_card_t t2 = amber_card(r5, C, 232);
    const amber_icon_t ia[5] = { AMBER_ICON_DOT, AMBER_ICON_RECORD,
                                 AMBER_ICON_PLAY, AMBER_ICON_PAUSE,
                                 AMBER_ICON_HEART };
    const amber_icon_t ib[5] = { AMBER_ICON_BUBBLE, AMBER_ICON_POINTER,
                                 AMBER_ICON_CHECK, AMBER_ICON_PLUS,
                                 AMBER_ICON_NONE };
    vqe_node_t * irow1 = rowbox(t2.body, 16, VQE_ALIGN_CENTER,
                                VQE_ALIGN_CENTER, CW);
    for(int i = 0; i < 5; i++)
        amber_icon(irow1, ia[i], 24, t->accent_ink);
    vqe_node_t * irow2 = rowbox(t2.body, 16, VQE_ALIGN_CENTER,
                                VQE_ALIGN_CENTER, CW);
    for(int i = 0; i < 4; i++)
        amber_icon(irow2, ib[i], 24, t->accent_ink);

    amber_card_t t3 = amber_card(r5, C, 232);
    t3.root->style.pad_top = t3.root->style.pad_bottom = 6;
    amber_row_t rw1 = amber_row(t3.body, CW, "Pulse", "Resting 64 bpm", "72");
    amber_row_t rw2 = amber_row(t3.body, CW, "Oxygen", "SpO2 average", "98");
    amber_row_t rw3 = amber_row(t3.body, CW, "Sleep", "7 h 20 min", "86");
    (void)rw1; (void)rw2; (void)rw3;

    /* footer */
    caption(page, "AMBER  -  14 components  -  dark");
}

static void render_dark(const char * path)
{
    const int W = 760, H = 1360;
    uint32_t * fb = (uint32_t *)calloc((size_t)W * H, sizeof(uint32_t));
    if(!fb) return;

    amber_theme_t theme = amber_theme_dark();
    amber_theme_use(&theme);

    vqe_node_t * page = new_page(W, H, 28, 12);
    build_dark(page);

    vqe_display_t * d = vqe_display_create(W, H, fb);
    vqe_display_set_root(d, page);
    vqe_display_refresh(d);
    save(path, fb, W, H);

    vqe_display_free(d);
    vqe_node_delete(page);
    free(fb);
}

/*============================================================================
 * LIGHT SHEET
 *===========================================================================*/

static void section_head(vqe_node_t * page, int32_t w, const char * text)
{
    rule(page, w);
    vqe_node_t * l = caption(page, text);
    (void)l;
}

static void build_light(vqe_node_t * page)
{
    const amber_theme_t * t = amber_theme();
    const int32_t W = 696;

    /* header */
    vqe_node_t * head = rowbox(page, 0, VQE_ALIGN_BETWEEN, VQE_ALIGN_CENTER, W);
    vqe_node_t * title = vqe_label(head, "AMBER", amber_font(22), t->text);
    title->style.wrap = false;
    title->style.letter_space = 2;
    vqe_node_t * sub = vqe_label(head, "light theme  -  cream paper",
                                 amber_font(12), t->muted);
    sub->style.wrap = false;

    /* 1. tiles */
    section_head(page, W, "ICON TILES");
    vqe_node_t * r1 = rowbox(page, 30, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    amber_tile_t a1 = amber_tile(r1, 96, AMBER_ICON_HEART, AMBER_TILE_SOLID);
    amber_tile_t a2 = amber_tile(r1, 96, AMBER_ICON_PLAY, AMBER_TILE_OUTLINE);
    amber_tile_t a3 = amber_tile(r1, 96, AMBER_ICON_DOT, AMBER_TILE_ROUND_OUTLINE);
    amber_tile_t a4 = amber_tile(r1, 96, AMBER_ICON_BUBBLE, AMBER_TILE_RIM);
    (void)a1; (void)a2; (void)a3; (void)a4;

    /* 2. round buttons */
    section_head(page, W, "ROUND ICON BUTTONS");
    vqe_node_t * r2 = rowbox(page, 30, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    amber_tile_t b1 = amber_tile(r2, 88, AMBER_ICON_RECORD,
                                 AMBER_TILE_ROUND_OUTLINE);
    amber_tile_t b2 = amber_tile(r2, 88, AMBER_ICON_BUBBLE,
                                 AMBER_TILE_ROUND_OUTLINE);
    amber_tile_t b3 = amber_tile(r2, 88, AMBER_ICON_HEART, AMBER_TILE_ROUND);
    amber_tile_t b4 = amber_tile(r2, 88, AMBER_ICON_POINTER, AMBER_TILE_RIM);
    (void)b1; (void)b2; (void)b3; (void)b4;

    /* 3. rows */
    section_head(page, W, "ROWS");
    amber_row_t w1 = amber_row(page, W, "Morning walk", "4.2 km  -  52 min",
                               "312");
    amber_row_t w2 = amber_row(page, W, "Deep focus", "2 h 15 min", "86");
    amber_row_t w3 = amber_row(page, W, "Evening stretch", "18 min", "94");
    (void)w1; (void)w2; (void)w3;

    /* 4. glyphs */
    section_head(page, W, "GLYPH SET");
    const amber_icon_t g1[5] = { AMBER_ICON_PLAY, AMBER_ICON_HEART,
                                 AMBER_ICON_POINTER, AMBER_ICON_BUBBLE,
                                 AMBER_ICON_RECORD };
    const amber_icon_t g2[4] = { AMBER_ICON_DOT, AMBER_ICON_PAUSE,
                                 AMBER_ICON_CHECK, AMBER_ICON_PLUS };
    vqe_node_t * gr1 = rowbox(page, 34, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    for(int i = 0; i < 5; i++) amber_icon(gr1, g1[i], 32, t->text);
    vqe_node_t * gr2 = rowbox(page, 34, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    for(int i = 0; i < 4; i++) amber_icon(gr2, g2[i], 32, t->text);

    /* 5. instruments */
    section_head(page, W, "GAUGES AND CHARTS");
    vqe_node_t * r5 = rowbox(page, 26, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    amber_ring_t ring = amber_ring(r5, 120, 14, 68);
    amber_dial_t dial = amber_dial(r5, 160, 54);
    const int16_t bv[5] = { -40, -64, -86, 92, 100 };
    amber_bars_t bars = amber_bars(r5, 130, 104, bv, 5);
    amber_rings_t rgs = amber_rings(r5, 120, 52);
    (void)ring; (void)dial; (void)bars; (void)rgs;

    /* 6. controls */
    section_head(page, W, "CONTROLS");
    vqe_node_t * r6 = rowbox(page, 22, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    amber_slider_t sl = amber_slider(r6, 220, 58);
    amber_toggle_t tg1 = amber_toggle(r6, true);
    amber_toggle_t tg2 = amber_toggle(r6, false);
    amber_pill_t p1 = amber_pill(r6, "Start", AMBER_PILL_GLOW, 112, 44);
    amber_pill_t p2 = amber_pill(r6, "Later", AMBER_PILL_OUTLINE, 102, 44);
    (void)sl; (void)tg1; (void)tg2; (void)p1; (void)p2;

    vqe_node_t * r7 = rowbox(page, 22, VQE_ALIGN_START, VQE_ALIGN_CENTER, W);
    amber_blob_t blob = amber_blob(r7, 230, AMBER_ICON_CHECK);
    amber_meter_t mt = amber_meter(r7, 200, 24, 72);
    amber_pill_t p3 = amber_pill(r7, "Save", AMBER_PILL_FILL, 128, 44);
    (void)blob; (void)mt; (void)p3;

    rule(page, W);
    caption(page, "AMBER  -  14 components  -  light");
}

static void render_light(const char * path)
{
    const int W = 760, H = 1180;
    uint32_t * fb = (uint32_t *)calloc((size_t)W * H, sizeof(uint32_t));
    if(!fb) return;

    amber_theme_t theme = amber_theme_light();
    amber_theme_use(&theme);

    vqe_node_t * page = new_page(W, H, 32, 14);
    build_light(page);

    vqe_display_t * d = vqe_display_create(W, H, fb);
    vqe_display_set_root(d, page);
    vqe_display_refresh(d);
    save(path, fb, W, H);

    vqe_display_free(d);
    vqe_node_delete(page);
    free(fb);
}

/*============================================================================
 * MAIN
 *===========================================================================*/

int main(int argc, char ** argv)
{
    const char * out = argc > 1 ? argv[1] : "out";
    char path[512];
    amber_font_dir("engine/fonts");

    snprintf(path, sizeof(path), "%s/amber-dark.png", out);
    render_dark(path);
    printf("wrote %s\n", path);

    snprintf(path, sizeof(path), "%s/amber-light.png", out);
    render_light(path);
    printf("wrote %s\n", path);
    return 0;
}
