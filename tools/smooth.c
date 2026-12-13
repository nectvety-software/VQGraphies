/**
 * @file smooth.c
 * @brief Rendering-smoothness checks for the VQE engine.
 *
 * Three properties make a software-rendered UI feel smooth, and all three are
 * measurable without a screen:
 *
 *   1. Edges are anti-aliased and uniform — a line must deposit the same ink
 *      at 45 degrees as at 0, an arc the same ink along its sweep, and a
 *      rounded rectangle must not stair-step.
 *   2. Animation is frame-rate independent and curved — sampling the same
 *      animation at 8 ms and at 33 ms steps must land on the same positions.
 *   3. A frame fits the budget — the worst frame, not the average, decides
 *      whether the UI stutters.
 *
 * Exits non-zero on the first broken property so ./build.sh check fails.
 */

#include "vqe.h"
#include "vqe_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 400
#define H 320

static int checks;
static int failures;

static uint32_t fb[W * H];
static vqe_canvas_t canvas;

static void check(bool ok, const char * what)
{
    checks++;
    if(!ok) {
        failures++;
        printf("  FAIL %s\n", what);
    }
}

static void blank(void)
{
    for(size_t i = 0; i < (size_t)W * H; i++) fb[i] = 0xFF000000u;
    vqe__canvas_init(&canvas, fb, W, H);
}

/*============================================================================
 * INK MEASUREMENT
 *===========================================================================*/

/** Sum of coverage (0..255 scaled to 1.0) inside a square window. */
static double ink_box(int x0, int y0, int x1, int y1)
{
    double s = 0.0;
    for(int y = y0; y <= y1; y++) {
        if(y < 0 || y >= H) continue;
        for(int x = x0; x <= x1; x++) {
            if(x < 0 || x >= W) continue;
            s += (double)(fb[(size_t)y * W + x] & 0xFF) / 255.0;
        }
    }
    return s;
}

/*============================================================================
 * 1. SHAPE UNIFORMITY
 *===========================================================================*/

/** A line must deposit the same ink whatever its angle. */
static void check_line_uniformity(void)
{
    static const int angles[] = { 0, 15, 30, 45, 60, 75, 90 };
    double lo = 1e30, hi = 0.0;

    for(size_t i = 0; i < sizeof(angles) / sizeof(angles[0]); i++) {
        blank();

        double rad = (double)angles[i] * 3.14159265358979 / 180.0;
        int x0 = 40, y0 = 40;
        int x1 = x0 + (int)lround(cos(rad) * 100.0);
        int y1 = y0 + (int)lround(sin(rad) * 100.0);

        vqe__canvas_line(&canvas, x0, y0, x1, y1, 3, VQE_WHITE, 255);

        double s = ink_box(0, 0, 200, 200);
        if(s < lo) lo = s;
        if(s > hi) hi = s;
    }

    double spread = (hi - lo) / lo * 100.0;
    printf("  line weight across 0..90 deg : %.1f%% spread\n", spread);
    check(spread < 10.0, "line weight is angle-independent");
}

/** An arc must be the same weight along its sweep, not beaded at the stamps. */
static void check_arc_uniformity(void)
{
    blank();
    vqe__canvas_arc(&canvas, 140, 140, 40, 135, 405, 8, VQE_WHITE, 255);

    double lo = 1e30, hi = 0.0;
    for(int i = 0; i < 5; i++) {
        double deg = 158.0 + 224.0 * (double)i / 4.0;
        double rad = deg * 3.14159265358979 / 180.0;
        int px = 140 + (int)lround(cos(rad) * 40.0);
        int py = 140 + (int)lround(sin(rad) * 40.0);

        double s = ink_box(px - 3, py - 3, px + 3, py + 3);
        if(s < lo) lo = s;
        if(s > hi) hi = s;
    }

    double spread = (hi - lo) / lo * 100.0;
    printf("  arc weight along the sweep    : %.1f%% spread\n", spread);
    check(spread < 20.0, "arc weight is uniform along the sweep");
}

/** A rounded corner must fade out, not cut off in a staircase. */
static void check_corner_is_antialiased(void)
{
    blank();
    vqe_area_t box = { 20, 20, 219, 119 };
    int32_t radius = 24;
    vqe__canvas_rect(&canvas, box, (int16_t)radius, VQE_WHITE, 255);

    /* Count distinct coverage values inside the top-left corner square. A
     * hard (non-AA) corner contains only 0 and 255 anywhere in that square. */
    int partial = 0;
    for(int y = box.y1; y <= box.y1 + radius; y++) {
        for(int x = box.x1; x <= box.x1 + radius; x++) {
            int v = (int)(fb[(size_t)y * W + x] & 0xFF);
            if(v > 8 && v < 247) partial++;
        }
    }
    printf("  partial pixels in the corner : %d\n", partial);
    check(partial >= 8, "rounded corner is anti-aliased");

    /* And the corner must not overshoot the shape. */
    check((fb[(size_t)box.y1 * W + box.x1] & 0xFF) < 100,
          "outer corner pixel is mostly empty");
    check((fb[(size_t)60 * W + 60] & 0xFF) == 255, "interior pixel is solid");
}

/** A soft shadow must fall off monotonically, with no band ledge. */
static void check_shadow_falloff(void)
{
    blank();
    vqe_area_t card = { 80, 60, 159, 109 };

    /* Same construction draw_shadow uses. */
    int spread = 14;
    int dy = 5;
    vqe_area_t base = card;
    base.y1 += dy;
    base.y2 += dy;

    for(int i = spread; i >= 1; i--) {
        double t = (double)i / (double)spread;
        int alpha = (int)(90.0 * (1.0 - t) * (1.0 - t));
        if(alpha <= 0) continue;
        vqe_area_t ring = base;
        ring.x1 -= i; ring.x2 += i;
        ring.y1 -= i; ring.y2 += i;
        vqe__canvas_border(&canvas, ring, (int16_t)(12 + i), 1, VQE_BLACK,
                           (uint8_t)alpha);
    }
    vqe__canvas_rect(&canvas, card, 12, VQE_RGB(250, 250, 252), 255);

    int y0 = card.y2 + dy + 2;
    int prev = (int)(fb[(size_t)y0 * W + 120] & 0xFF);
    int jumps = 0, nonmono = 0;
    for(int y = y0 + 1; y < y0 + 14; y++) {
        int v = (int)(fb[(size_t)y * W + 120] & 0xFF);
        if(v < prev - 1) nonmono++;
        if(v - prev > 14) jumps++;
        prev = v;
    }
    printf("  shadow: %d reversals, %d hard steps\n", nonmono, jumps);
    check(nonmono == 0, "shadow falls off monotonically");
    check(jumps == 0, "shadow has no band ledge");
}

/*============================================================================
 * 2. ANIMATION
 *===========================================================================*/

/** Every curve must start at 0, end at 1 and never overshoot. */
static void check_ease_curves(void)
{
    for(int e = 0; e < VQE_EASE_COUNT; e++) {
        check(vqe_ease((vqe_ease_t)e, 0.0f) == 0.0f,
              "ease starts at 0");
        check(vqe_ease((vqe_ease_t)e, 1.0f) == 1.0f,
              "ease ends at 1");

        float prev = -1.0f;
        bool monotonic = true, in_range = true;
        for(int i = 0; i <= 100; i++) {
            float v = vqe_ease((vqe_ease_t)e, (float)i / 100.0f);
            if(v < prev - 1e-6f) monotonic = false;
            if(v < -1e-6f || v > 1.0f + 1e-6f) in_range = false;
            prev = v;
        }
        check(monotonic, "ease is monotonic");
        check(in_range, "ease stays within 0..1");
    }

    /* The curves must actually differ, or selecting one is pointless. */
    float distinct = 0.0f;
    for(int e = 1; e < VQE_EASE_COUNT; e++) {
        float d = vqe_ease((vqe_ease_t)e, 0.5f)
                  - vqe_ease((vqe_ease_t)(e - 1), 0.5f);
        if(d < 0.0f) d = -d;
        distinct += d;
    }
    printf("  5 curves differ by %.3f at t=0.5\n", distinct);
    check(distinct > 0.15f, "easing curves are distinguishable");
}

/**
 * An animation must land on the same value whether it is sampled at 8 ms or
 * 33 ms steps. A fixed-per-frame step would fail this; a time-based one
 * cannot.
 */
static void check_frame_rate_independence(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_display_t * d = vqe_display_create(W, H, fbb);

    /* One tall column that overflows the screen, so scroll has real range. */
    vqe_node_t * scroller = vqe_node_new(NULL);
    vqe_node_set_flow(scroller, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 4);
    scroller->flags |= VQE_FLAG_SCROLL;
    vqe_node_set_size(scroller, W, H);
    for(int i = 0; i < 40; i++) {
        vqe_node_t * row = vqe_node_new(scroller);
        row->style.h = 40;
        row->style.bg = VQE_WHITE;
        row->style.bg_opa = 255;
    }
    vqe_display_set_root(d, scroller);
    vqe_display_refresh(d);

    int32_t target = scroller->content_h - H;
    if(target < 300) target = 300;

    /* Sample the same 200 ms animation at two very different frame rates. */
    int32_t got[2] = { 0, 0 };
    static const uint32_t steps[2] = { 8, 33 };

    for(int k = 0; k < 2; k++) {
        scroller->scroll_y = 0;
        vqe_anim_scroll_ease(scroller, target, 200, VQE_EASE_IN_OUT);

        uint32_t elapsed = 0;
        while(elapsed < 200) {
            vqe_tick(steps[k]);
            elapsed += steps[k];
            vqe_display_refresh(d);
        }
        got[k] = scroller->scroll_y;
    }

    printf("  scroll after 200 ms: 8 ms -> %d, 33 ms -> %d (target %d)\n",
           got[0], got[1], target);
    check(got[0] == target, "animation reaches its target");
    check(abs(got[0] - got[1]) <= 1, "animation is frame-rate independent");

    vqe_anim_stop(scroller);
    vqe_node_delete(scroller);
    vqe_display_free(d);
    free(fbb);
}

/** A fade must pass through intermediate opacities, not snap. */
static void check_fade_interpolates(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_display_t * d = vqe_display_create(W, H, fbb);
    vqe_node_t * root = vqe_node_new(NULL);
    root->style.bg = VQE_WHITE;
    root->style.bg_opa = 255;
    vqe_node_set_size(root, 100, 100);
    vqe_display_set_root(d, root);

    root->style.opa = 255;
    vqe_anim_fade_ease(root, 0, 100, VQE_EASE_LINEAR);

    int seen = 0;
    uint8_t prev = root->style.opa;
    for(int i = 0; i < 12; i++) {
        vqe_tick(10);
        vqe_display_refresh(d);
        if(root->style.opa < prev) seen++;
        prev = root->style.opa;
    }

    printf("  fade produced %d intermediate steps\n", seen);
    check(seen >= 6, "fade interpolates rather than snapping");
    check(root->style.opa == 0, "fade reaches its target opacity");

    vqe_display_free(d);
    free(fbb);
}

/*============================================================================
 * 3. FRAME BUDGET
 *===========================================================================*/

static int node_count(vqe_node_t * n)
{
    if(!n) return 0;
    int c = 1;
    for(vqe_node_t * ch = n->first; ch; ch = ch->next) c += node_count(ch);
    return c;
}

/** A realistic page must render inside the 60 Hz budget. */
static void check_frame_budget(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_display_t * d = vqe_display_create(W, H, fbb);
    vqe_font_t * font = vqe_font_open("engine/fonts/Montserrat-Medium.ttf", 14);

    vqe_node_t * root = vqe_node_new(NULL);
    vqe_node_set_flow(root, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 8);
    root->style.bg = VQE_RGB(245, 246, 250);
    root->style.bg_opa = 255;
    root->style.pad_top = root->style.pad_bottom = 12;
    root->style.pad_left = root->style.pad_right = 12;
    vqe_display_set_root(d, root);

    /* 36 cards: ~150 nodes, a plausible full screen of content. */
    for(int i = 0; i < 36; i++) {
        vqe_node_t * card = vqe_node_new(root);
        card->style.bg = VQE_WHITE;
        card->style.bg_opa = 255;
        card->style.radius = 12;
        card->style.border_w = 1;
        card->style.border_opa = 255;
        card->style.border = VQE_RGB(226, 228, 235);
        card->style.pad_top = card->style.pad_bottom = 8;
        card->style.pad_left = card->style.pad_right = 10;
        card->style.h = 46;
        card->style.grow = false;

        vqe_label(card, "Card title", font, VQE_RGB(30, 32, 40));
        vqe_label(card, "supporting detail", font, VQE_RGB(120, 124, 138));
    }

    /* Warm the glyph cache and the branch predictors. */
    for(int i = 0; i < 5; i++) vqe_display_refresh(d);

    vqe_frame_reset();
    int N = 60;
    for(int i = 0; i < N; i++) {
        root->scroll_y = i % 30;
        vqe_display_refresh(d);
    }

    int nodes = node_count(root);
    float avg = 0.0f;
    for(int i = 0; i < N; i++) avg += vqe_frame_last_ms();
    avg /= (float)N;

    printf("  %d nodes: last %.2f ms, peak %.2f ms, %u frames\n",
           nodes, vqe_frame_last_ms(), vqe_frame_peak_ms(),
           vqe_frame_count());

    check(vqe_frame_last_ms() > 0.0f, "frame time is measured");
    /* On Windows the fallback clock is coarse, so assert the peak, which is
     * what a caller would use to detect a dropped frame. */
    check(vqe_frame_peak_ms() < 16.7f, "worst frame fits a 60 Hz budget");
    check(vqe_frame_count() == (uint32_t)N, "every frame is counted");

    (void)avg;
    vqe_display_free(d);
    free(fbb);
}

int main(void)
{
    printf("smoothness\n");

    printf("  --- shape uniformity ---\n");
    check_line_uniformity();
    check_arc_uniformity();
    check_corner_is_antialiased();
    check_shadow_falloff();

    printf("  --- animation ---\n");
    check_ease_curves();
    check_frame_rate_independence();
    check_fade_interpolates();

    printf("  --- frame budget ---\n");
    check_frame_budget();

    printf("%d checks, %d failures\n", checks, failures);
    vqe_font_close_all();
    return failures == 0 ? 0 : 1;
}
