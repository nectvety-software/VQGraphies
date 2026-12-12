/**
 * @file engine_demo.c
 * @brief Renders a VQE screen, checks input, writes PNGs.
 *
 * Build:  ./build.sh engine-demo
 * Run:    ./build/engine_demo out
 *
 * The screen is drawn twice, with a light and a dark palette, to show that
 * the engine takes its colours from data. Before the second frame the demo
 * feeds pointer events: a switch toggle, a slider drag and a button click.
 */

#include "vqe.h"
#include "png_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 720
#define H 1280

typedef struct {
    vqe_color_t canvas, surface, surface_hi, ink, ink_soft, ink_faint;
    vqe_color_t accent, on_accent, hairline, positive, track;
} palette_t;

typedef struct {
    vqe_font_t * caption;   /* 12 */
    vqe_font_t * body;      /* 14 */
    vqe_font_t * title;     /* 20 */
    vqe_font_t * display;   /* 40 */
} fonts_t;

typedef struct {
    vqe_node_t * root;
    vqe_node_t * sw;
    vqe_node_t * slider;
    vqe_node_t * deploy;
} scene_t;

static int checks;
static int fails;

static void check(bool ok, const char * what)
{
    checks++;
    if(!ok) {
        fails++;
        printf("  FAIL  %s\n", what);
    }
}

/*============================================================================
 * HELPERS
 *===========================================================================*/

static vqe_node_t * surface(vqe_node_t * parent, const palette_t * p)
{
    vqe_node_t * n = vqe_node_new(parent);
    n->style.bg = p->surface;
    n->style.bg_opa = 255;
    n->style.radius = 20;
    n->style.shadow_w = 18;
    n->style.shadow_dy = 6;
    n->style.shadow_opa = 34;
    vqe_style_pad(&n->style, 20);
    vqe_node_set_flow(n, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 12);
    vqe_node_set_pct(n, 100, 0);
    return n;
}

static vqe_node_t * chip(vqe_node_t * parent, const char * text,
                         vqe_font_t * font, vqe_color_t bg, vqe_color_t ink)
{
    vqe_node_t * n = vqe_label(parent, text, font, ink);
    n->style.bg = bg;
    n->style.bg_opa = 255;
    n->style.radius = 100;
    vqe_style_pad_hor(&n->style, 10);
    vqe_style_pad_ver(&n->style, 5);
    vqe_node_set_size(n, VQE_SIZE_CONTENT, VQE_SIZE_CONTENT);
    return n;
}

static vqe_node_t * row(vqe_node_t * parent, vqe_align_t main, int16_t gap,
                        int32_t h)
{
    vqe_node_t * n = vqe_node_new(parent);
    vqe_node_set_flow(n, VQE_FLOW_ROW, main, VQE_ALIGN_CENTER, gap);
    vqe_node_set_pct(n, 100, 0);
    if(h > 0) vqe_node_set_size(n, VQE_SIZE_CONTENT, h);
    return n;
}

static void text(vqe_node_t * parent, const char * s, vqe_font_t * font,
                 vqe_color_t ink)
{
    vqe_label(parent, s, font, ink);
}

/*============================================================================
 * SCENE
 *===========================================================================*/

static scene_t build(const palette_t * p, const fonts_t * f)
{
    scene_t sc;
    memset(&sc, 0, sizeof(sc));

    vqe_node_t * root = vqe_node_new(NULL);
    sc.root = root;
    root->style.bg = p->canvas;
    root->style.bg_opa = 255;
    vqe_style_pad(&root->style, 24);
    vqe_node_set_flow(root, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 18);
    root->flags |= VQE_FLAG_SCROLL;

    /* ---- Header ---- */
    vqe_node_t * head = row(root, VQE_ALIGN_BETWEEN, 12, 0);
    vqe_node_t * head_text = vqe_node_new(head);
    vqe_node_set_flow(head_text, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_START, 2);
    text(head_text, "FLEET / LIVE", f->caption, p->ink_soft);
    text(head_text, "VQGraphies", f->display, p->ink);

    chip(head, "SYNCED", f->caption,
         vqe_mix(p->positive, p->surface, 220),
         vqe_mix(p->positive, p->ink, 120));

    /* ---- Stat tiles ---- */
    vqe_node_t * stats = row(root, VQE_ALIGN_START, 16, 112);
    stats->cross_align = VQE_ALIGN_STRETCH;

    for(int i = 0; i < 2; i++) {
        vqe_node_t * tile = surface(stats, p);
        tile->style.grow = true;
        tile->style.shadow_w = 0;
        vqe_node_set_pct(tile, 0, 0);
        vqe_style_pad(&tile->style, 18);
        vqe_node_set_flow(tile, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                          VQE_ALIGN_STRETCH, 4);

        text(tile, i ? "LATENCY P95" : "ACTIVE NODES", f->caption,
             p->ink_soft);
        text(tile, i ? "38 ms" : "1,284", f->title, p->ink);

        vqe_node_t * delta = vqe_node_new(tile);
        vqe_node_set_flow(delta, VQE_FLOW_ROW, VQE_ALIGN_START,
                          VQE_ALIGN_CENTER, 0);
        chip(delta, i ? "-4.1%" : "+12.4%", f->caption,
             vqe_mix(p->positive, p->surface, 220),
             vqe_mix(p->positive, p->ink, 120));
    }

    /* ---- Trend card ---- */
    vqe_node_t * trend = surface(root, p);
    vqe_node_t * trend_head = row(trend, VQE_ALIGN_BETWEEN, 8, 0);
    text(trend_head, "Throughput", f->title, p->ink);
    chip(trend_head, "60 s", f->caption,
         vqe_mix(p->ink_faint, p->surface, 230), p->ink_soft);

    vqe_node_t * chart = vqe_chart(trend);
    vqe_node_set_pct(chart, 100, 0);
    chart->style.accent = p->accent;
    chart->style.track = p->hairline;

    static const int32_t seed[24] = {
        42, 51, 48, 63, 58, 66, 74, 69, 81, 77, 88, 92,
        85, 79, 91, 97, 103, 96, 108, 112, 104, 99, 111, 118
    };
    for(int i = 0; i < 24; i++) vqe_node_add_point(chart, seed[i]);

    /* ---- Form card ---- */
    vqe_node_t * form = surface(root, p);

    vqe_node_t * cap = row(form, VQE_ALIGN_BETWEEN, 8, 0);
    text(cap, "Capacity", f->title, p->ink);
    text(cap, "68%", f->body, p->ink);

    vqe_node_t * bar = vqe_bar(form);
    vqe_node_set_pct(bar, 100, 0);
    bar->style.track = p->track;
    bar->style.accent = p->accent;
    bar->value = 68;

    vqe_node_t * slope = row(form, VQE_ALIGN_BETWEEN, 8, 0);
    text(slope, "CPU LIMIT", f->caption, p->ink_soft);
    text(slope, "72", f->body, p->ink);

    sc.slider = vqe_slider(form);
    vqe_node_set_pct(sc.slider, 100, 0);
    sc.slider->style.track = p->track;
    sc.slider->style.accent = p->accent;
    sc.slider->style.knob = p->surface;
    sc.slider->value = 72;

    vqe_node_t * sw_row = row(form, VQE_ALIGN_BETWEEN, 8, 38);
    text(sw_row, "Page on failure", f->body, p->ink);

    sc.sw = vqe_switch(sw_row);
    sc.sw->style.track = p->track;
    sc.sw->style.accent = p->accent;
    sc.sw->style.knob = p->surface;
    sc.sw->flags |= VQE_FLAG_CHECKED;

    vqe_node_t * check = vqe_checkbox(form,
        "I understand this restarts 1,284 nodes", f->body, true);
    check->style.accent = p->accent;
    check->style.border = p->ink_faint;
    check->style.text = p->ink;

    /* ---- Gauge card ---- */
    vqe_node_t * gauge = surface(root, p);
    vqe_node_set_flow(gauge, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_CENTER, 20);

    vqe_node_t * arc = vqe_arc(gauge);
    vqe_node_set_size(arc, 150, 150);
    arc->style.track = p->track;
    arc->style.accent = p->accent;
    arc->value = 87;

    vqe_node_t * gauge_text = vqe_node_new(gauge);
    gauge_text->style.grow = true;
    vqe_node_set_flow(gauge_text, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_START, 2);
    text(gauge_text, "Uptime", f->caption, p->ink_soft);
    text(gauge_text, "87%", f->display, p->ink);
    text(gauge_text, "30 days", f->body, p->ink_soft);

    /* ---- Actions ---- */
    vqe_node_t * actions = row(root, VQE_ALIGN_START, 12, 0);

    sc.deploy = vqe_button(actions, "Deploy", f->body, p->accent,
                           p->on_accent, 14);
    vqe_node_t * rollback = vqe_button(actions, "Rollback", f->body,
                                       p->surface, p->ink, 14);
    rollback->style.bg_opa = 0;
    rollback->style.border_w = 1;
    rollback->style.border = p->hairline;
    rollback->style.border_opa = 255;

    return sc;
}

/*============================================================================
 * INPUT CHECKS
 *===========================================================================*/

static int taps;
static int ticks;

static void on_deploy(vqe_node_t * n, void * user)
{
    (void)n; (void)user;
    taps++;
}

static void on_tick(void * user)
{
    (void)user;
    ticks++;
}

static void run_input(vqe_display_t * d, scene_t * sc)
{
    /* Switch: a press toggles it. */
    bool before = vqe_node_checked(sc->sw);
    int32_t cx = sc->sw->x + sc->sw->w / 2;
    int32_t cy = sc->sw->y + sc->sw->h / 2;
    vqe_input_pointer(d, cx, cy, true);
    vqe_input_pointer(d, cx, cy, false);
    check(vqe_node_checked(sc->sw) != before, "switch toggles on press");

    /* Slider: press at one quarter of the track. */
    int32_t sx = sc->slider->x + sc->slider->w / 4;
    int32_t sy = sc->slider->y + sc->slider->h / 2;
    vqe_input_pointer(d, sx, sy, true);
    vqe_input_move(d, sx, sy);
    vqe_input_pointer(d, sx, sy, false);
    check(sc->slider->value < 40, "slider follows the pointer");
    check(sc->slider->value >= sc->slider->min, "slider stays in range");

    /* Button: press and release over it. */
    vqe_node_set_tap(sc->deploy, on_deploy, NULL);
    int32_t bx = sc->deploy->x + sc->deploy->w / 2;
    int32_t by = sc->deploy->y + sc->deploy->h / 2;
    vqe_input_pointer(d, bx, by, true);
    vqe_input_pointer(d, bx, by, false);
    check(taps == 1, "button reports one tap");
}

/*============================================================================
 * MAIN
 *===========================================================================*/

int main(int argc, char ** argv)
{
    const char * outdir = argc > 1 ? argv[1] : "out";
    const char * ttf = "engine/fonts/Montserrat-Medium.ttf";

    fonts_t f;
    f.caption = vqe_font_open(ttf, 12);
    f.body    = vqe_font_open(ttf, 14);
    f.title   = vqe_font_open(ttf, 20);
    f.display = vqe_font_open(ttf, 40);

    if(!f.caption || !f.body || !f.title || !f.display) {
        fprintf(stderr, "cannot open %s\n", ttf);
        return 1;
    }

    palette_t light = {
        .canvas = vqe_hex(0xF5F6FA), .surface = vqe_hex(0xFFFFFF),
        .surface_hi = vqe_hex(0xF0F2F8), .ink = vqe_hex(0x14161C),
        .ink_soft = vqe_hex(0x51576A), .ink_faint = vqe_hex(0x767D91),
        .accent = vqe_hex(0x4F5BD5), .on_accent = vqe_hex(0xFFFFFF),
        .hairline = vqe_hex(0xE2E5EF), .positive = vqe_hex(0x1E9E6A),
        .track = vqe_hex(0xE6E9F2)
    };

    palette_t dark = {
        .canvas = vqe_hex(0x0B0C0F), .surface = vqe_hex(0x14161B),
        .surface_hi = vqe_hex(0x1D2028), .ink = vqe_hex(0xF3EFE8),
        .ink_soft = vqe_hex(0xB3AEA4), .ink_faint = vqe_hex(0x6F6A62),
        .accent = vqe_hex(0xF09B3C), .on_accent = vqe_hex(0x1A1206),
        .hairline = vqe_hex(0x2A2D36), .positive = vqe_hex(0x59C08A),
        .track = vqe_hex(0x101216)
    };

    uint32_t * fb = (uint32_t *)calloc((size_t)W * H, 4);
    uint8_t  * rgb = (uint8_t *)malloc((size_t)W * H * 3);
    if(!fb || !rgb) return 1;

    vqe_display_t * d = vqe_display_create(W, H, fb);
    if(!d) return 1;

    int32_t timer = vqe_timer_add(10, on_tick, NULL);
    vqe_tick(25);
    check(ticks >= 2, "timer fires on tick");
    vqe_timer_cancel(timer);

    const palette_t * pals[2] = { &light, &dark };
    const char * names[2] = { "vqe-light.png", "vqe-dark.png" };

    for(int i = 0; i < 2; i++) {
        scene_t sc = build(pals[i], &f);
        vqe_display_set_root(d, sc.root);

        vqe_display_refresh(d);       /* lays out the tree */

        check(sc.root->w == W, "root fills the width");
        check(sc.sw->x > 0 && sc.sw->x + sc.sw->w <= W,
              "switch is inside the screen");
        check(sc.deploy->h > 20, "button has a height");

        if(i == 0) run_input(d, &sc);

        vqe_display_refresh(d);

        for(size_t k = 0; k < (size_t)W * H; k++) {
            uint32_t px = fb[k];
            rgb[k * 3 + 0] = (uint8_t)((px >> 16) & 0xFF);
            rgb[k * 3 + 1] = (uint8_t)((px >> 8) & 0xFF);
            rgb[k * 3 + 2] = (uint8_t)(px & 0xFF);
        }

        char path[512];
        snprintf(path, sizeof(path), "%s/%s", outdir, names[i]);

        if(!png_write_rgb(path, rgb, W, H)) {
            fprintf(stderr, "cannot write %s\n", path);
            fails++;
        }
        else {
            printf("  wrote %s\n", path);
        }

        vqe_node_delete(sc.root);
        vqe_display_set_root(d, NULL);
    }

    printf("%d checks, %d failures\n", checks, fails);

    vqe_display_free(d);
    vqe_font_close_all();
    free(rgb);
    free(fb);

    return fails ? 1 : 0;
}
