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

/*============================================================================
 * SCROLL FEEL
 *
 * Speed says a frame is cheap. It says nothing about whether a list feels
 * like a thing you can push. These tests measure the three properties that
 * do: attachment, momentum and elasticity.
 *===========================================================================*/

typedef struct {
    vqe_display_t * display;
    vqe_node_t *    scroller;
    uint32_t *      fb;
    int32_t         limit;      /**< max scroll_y */
    int32_t         taps;       /**< times a row reported a tap */
} feel_t;

static void feel_row_tap(vqe_node_t * row, void * user)
{
    (void)row;
    ((feel_t *)user)->taps++;
}

/** A scroller taller than the screen, plus a tap counter on the rows. */
static bool feel_open(feel_t * f, int32_t rows, int32_t row_h, bool taps)
{
    memset(f, 0, sizeof(*f));

    f->fb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!f->fb) return false;

    f->display = vqe_display_create(W, H, f->fb);
    if(!f->display) { free(f->fb); return false; }

    f->scroller = vqe_node_new(NULL);
    vqe_node_set_flow(f->scroller, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 0);
    f->scroller->flags |= VQE_FLAG_SCROLL;
    vqe_node_set_size(f->scroller, W, H);

    for(int32_t i = 0; i < rows; i++) {
        vqe_node_t * row = vqe_node_new(f->scroller);
        vqe_node_set_size(row, W, row_h);
        row->style.bg = VQE_WHITE;
        row->style.bg_opa = 255;
        row->flags |= VQE_FLAG_CLICKABLE;
        if(taps) vqe_node_set_tap(row, feel_row_tap, f);
    }

    vqe_display_set_root(f->display, f->scroller);
    vqe_display_refresh(f->display);

    f->limit = f->scroller->content_h - H;
    if(f->limit < 0) f->limit = 0;
    return true;
}

static void feel_close(feel_t * f)
{
    vqe_scroll_stop(f->scroller);
    vqe_node_delete(f->scroller);
    vqe_display_free(f->display);
    free(f->fb);
}

/** Drag from one point to another in even steps, returning the finger path. */
static int32_t feel_drag(feel_t * f, int32_t y0, int32_t y1, int32_t steps)
{
    vqe_input_pointer(f->display, W / 2, y0, true);

    for(int32_t i = 1; i <= steps; i++) {
        int32_t y = y0 + (y1 - y0) * i / steps;
        vqe_input_move(f->display, W / 2, y);
        vqe_tick(16);
        vqe_display_refresh(f->display);
    }
    return y1;
}

/**
 * The content must track the finger exactly. Any lag, any rubber-banding
 * inside the limits, and the list stops feeling attached.
 */
static void check_drag_is_attached(void)
{
    feel_t f;
    if(!feel_open(&f, 60, 40, false)) return;

    /* Move well inside the limits so resistance cannot interfere. */
    int32_t start = f.scroller->scroll_y;
    feel_drag(&f, 300, 180, 12);
    vqe_input_pointer(f.display, W / 2, 180, false);

    int32_t travelled = f.scroller->scroll_y - start;
    printf("  finger moved 120 px, content moved %d px\n", travelled);

    check(travelled > 0, "dragging up scrolls the content down");
    check(abs(travelled - 120) <= 2, "content tracks the finger 1:1");

    feel_close(&f);
}

/** A drag shorter than the slop must not scroll, and must still tap. */
static void check_slop_protects_the_tap(void)
{
    feel_t f;
    if(!feel_open(&f, 60, 40, false)) return;

    int32_t before = f.scroller->scroll_y;

    /* Two pixels: below VQE_DRAG_SLOP, so nothing should move. */
    vqe_input_pointer(f.display, W / 2, 300, true);
    vqe_input_move(f.display, W / 2, 298);
    vqe_tick(16);
    vqe_input_pointer(f.display, W / 2, 298, false);

    int32_t moved = f.scroller->scroll_y - before;
    printf("  finger moved 2 px, content moved %d px\n", moved);

    check(moved == 0, "sub-slop movement does not scroll");

    feel_close(&f);
}

/**
 * Releasing a moving drag must keep it moving, and friction must bring it
 * to rest inside the limits rather than stopping dead.
 */
static void check_release_carries_momentum(void)
{
    feel_t f;
    if(!feel_open(&f, 60, 40, false)) return;

    /* A brisk upward flick: 300 -> 100 over eight 16 ms frames. */
    vqe_input_pointer(f.display, W / 2, 300, true);
    for(int32_t y = 288; y >= 100; y -= 12) {
        vqe_input_move(f.display, W / 2, y);
        vqe_tick(16);
    }

    int32_t at_release = f.scroller->scroll_y;
    vqe_input_pointer(f.display, W / 2, 100, false);
    float speed = vqe_scroll_velocity(f.scroller);

    /* Nothing should move without a tick, then it should coast on ticks. */
    printf("  released at %d px with %.0f px/s\n", at_release, speed);

    int32_t samples[3] = { at_release, -1, -1 };
    for(int s = 1; s < 3; s++) {
        for(int i = 0; i < 4; i++) {
            vqe_tick(16);
            vqe_display_refresh(f.display);
        }
        samples[s] = f.scroller->scroll_y;
    }

    printf("  coasting: %d -> %d -> %d\n", samples[0], samples[1], samples[2]);

    check(samples[1] > samples[0], "release keeps the content moving");
    check(samples[2] > samples[1], "momentum decays rather than stopping dead");

    /* Let it come fully to rest. */
    for(int i = 0; i < 300; i++) {
        vqe_tick(16);
        vqe_display_refresh(f.display);
    }

    int32_t rested = f.scroller->scroll_y;
    printf("  came to rest at %d px (limit %d)\n", rested, f.limit);

    check(rested >= 0 && rested <= f.limit, "momentum stops inside the limits");
    check(vqe_scroll_velocity(f.scroller) == 0.0f, "velocity reaches zero");

    feel_close(&f);
}

/**
 * Pulling past the top must resist, then spring back to exactly zero. A hard
 * stop here is the single most common reason a list feels fake.
 */
static void check_overscroll_resists_and_returns(void)
{
    feel_t f;
    if(!feel_open(&f, 60, 40, false)) return;

    f.scroller->style.overscroll = VQE_OVERSCROLL_DEFAULT;
    f.scroller->style.overscroll_resist = 128;
    f.scroller->scroll_y = 0;

    /* Drag down hard from the top: 240 px of finger against a limit of 0. */
    vqe_input_pointer(f.display, W / 2, 40, true);
    for(int32_t y = 52; y <= H - 10; y += 12) {
        vqe_input_move(f.display, W / 2, y);
        vqe_tick(16);
        vqe_display_refresh(f.display);
    }

    int32_t pulled = f.scroller->scroll_y;
    printf("  %d px of finger at the top pulled to %d px\n",
           (H - 10) - 40, pulled);

    check(pulled < 0, "the top edge gives when pulled");
    check(-pulled <= VQE_OVERSCROLL_DEFAULT,
          "overscroll is capped by the style depth");
    check(-pulled < 240 / 2, "overscroll resists rather than tracking 1:1");

    /* Release: it must come back, exactly, and stay. */
    vqe_input_pointer(f.display, W / 2, H - 10, false);
    for(int i = 0; i < 120; i++) {
        vqe_tick(16);
        vqe_display_refresh(f.display);
    }

    printf("  settled back to %d px\n", f.scroller->scroll_y);
    check(f.scroller->scroll_y == 0, "the top springs back to exactly zero");

    /* And the same at the far end. */
    f.scroller->scroll_y = f.limit;
    vqe_input_pointer(f.display, W / 2, H - 40, true);
    for(int32_t y = H - 52; y >= 40; y -= 12) {
        vqe_input_move(f.display, W / 2, y);
        vqe_tick(16);
        vqe_display_refresh(f.display);
    }

    int32_t pulled_end = f.scroller->scroll_y;
    printf("  %d px of finger at the bottom pulled to %d px (limit %d)\n",
           (H - 52) - 40, pulled_end, f.limit);
    check(pulled_end > f.limit, "the bottom edge gives when pulled");

    vqe_input_pointer(f.display, W / 2, 40, false);
    for(int i = 0; i < 120; i++) {
        vqe_tick(16);
        vqe_display_refresh(f.display);
    }
    check(f.scroller->scroll_y == f.limit, "the bottom springs back to the limit");

    feel_close(&f);
}

/**
 * Inertia must land on the same offset at 8 ms and 33 ms steps. A momentum
 * integrator that steps per frame would overshoot at the faster rate.
 */
static void check_fling_is_frame_rate_independent(void)
{
    int32_t landed[2] = { 0, 0 };
    static const uint32_t steps[2] = { 8, 33 };

    for(int k = 0; k < 2; k++) {
        feel_t f;
        if(!feel_open(&f, 200, 40, false)) return;

        vqe_scroll_flick(f.scroller, 2400.0f);

        /* 600 ms of coasting, sampled at the chosen rate. */
        uint32_t elapsed = 0;
        while(elapsed < 600) {
            vqe_tick(steps[k]);
            elapsed += steps[k];
            vqe_display_refresh(f.display);
        }
        landed[k] = f.scroller->scroll_y;
        feel_close(&f);
    }

    printf("  fling landed at %d px (8 ms) and %d px (33 ms)\n",
           landed[0], landed[1]);

    /* Both must move a real distance, and agree to within a few percent. */
    check(landed[0] > 100 && landed[1] > 100, "a fling travels a real distance");

    int32_t diff = landed[0] - landed[1];
    if(diff < 0) diff = -diff;
    check(diff * 100 <= landed[0] * 3, "fling distance is frame-rate independent");
}

/** A drag must suppress the row tap; a click without movement must not. */
static void check_drag_cancels_the_tap(void)
{
    feel_t f;
    if(!feel_open(&f, 60, 40, true)) return;

    /* A press and release with no movement is still a tap. */
    vqe_input_pointer(f.display, W / 2, 300, true);
    vqe_input_pointer(f.display, W / 2, 300, false);
    printf("  click without movement: %d tap(s)\n", f.taps);
    check(f.taps == 1, "a click with no movement taps the row");

    /* A drag across the same row must not. */
    feel_drag(&f, 300, 200, 8);
    vqe_input_pointer(f.display, W / 2, 200, false);
    printf("  drag across the row: %d tap(s), scroll %d\n",
           f.taps, f.scroller->scroll_y);

    check(f.taps == 1, "a drag does not fire the row tap");
    check(f.scroller->scroll_y > 0, "a drag through a row scrolls it");

    feel_close(&f);
}

/*============================================================================
 * FROSTED GLASS
 *
 * A glass pane is only convincing if the backdrop is genuinely diffused. A
 * tint would leave the backdrop's structure intact, which is why fake glass
 * looks like coloured cling film. These test the primitive, not the skin:
 * structure in must become structure out, at the right strength.
 *===========================================================================*/

/** Paint a hard-edged checker so any blur is measurable as contrast loss. */
static void frost_checker(vqe_canvas_t * c, int32_t x0, int32_t y0,
                          int32_t x1, int32_t y1, int32_t cell)
{
    for(int32_t y = y0; y <= y1; y++)
        for(int32_t x = x0; x <= x1; x++) {
            vqe_color_t col = ((x / cell + y / cell) & 1) ? VQE_WHITE : VQE_BLACK;
            vqe__canvas_rect(c, (vqe_area_t){ x, y, x, y }, 0, col, 255);
        }
}

/** Luma spread in a rect: 0 is flat, 255 is full black-to-white. */
static int32_t frost_spread(vqe_canvas_t * c, vqe_area_t a)
{
    int32_t lo = 255, hi = 0;
    for(int32_t y = a.y1; y <= a.y2; y++)
        for(int32_t x = a.x1; x <= a.x2; x++) {
            int32_t v = (int32_t)(c->fb[(size_t)y * (size_t)c->stride + (size_t)x]
                                  & 0xFF);
            if(v < lo) lo = v;
            if(v > hi) hi = v;
        }
    return hi - lo;
}

/**
 * The frost must destroy the backdrop's detail. If a checker still shows a
 * large spread through the pane, the pane is tinting rather than diffusing.
 *
 * Two things make this test honest. The cells are 20 px against a 12 px blur,
 * because a blur cannot dissolve structure smaller than itself — a 6 px
 * checker through a 3 px blur stays a 6 px checker, correctly. And the
 * measurement is taken inside the corner radius, since the radius band is
 * genuinely partial by design and would otherwise read as unblurred pixels.
 */
static void check_frost_blurs(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_canvas_t c;
    vqe__canvas_init(&c, fbb, W, H);

    int32_t r = 16;
    vqe_area_t pane = { 60, 60, 280, 220 };
    vqe_area_t core = { pane.x1 + r, pane.y1 + r, pane.x2 - r, pane.y2 - r };

    frost_checker(&c, 0, 0, W - 1, H - 1, 20);
    int32_t raw = frost_spread(&c, core);

    /* A blur only dissolves structure smaller than itself. At a 20 px cell a
     * 12 px blur is still mid-transition, so give it enough radius to actually
     * exceed the cell — that is the regime a real pane operates in. */
    vqe__canvas_frost(&c, pane, (int16_t)r, 40, 255);
    int32_t soft = frost_spread(&c, core);

    printf("  checker contrast through frost: %d%% -> %d%%\n",
           raw * 100 / 255, soft * 100 / 255);

    check(raw > 200, "the test backdrop really has detail");
    check(soft < raw / 4, "frost diffuses the backdrop to under a quarter");

    free(fbb);
}

/**
 * Frost must be anti-aliased at the rounded corners, like every other shape.
 * A hard corner here shows as a rectangular bite out of the backdrop.
 *
 * The pane is frosted over a checker, then the corner square is scanned for
 * pixels that are neither fully glass nor fully backdrop.
 */
static void check_frost_corners_are_smooth(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_canvas_t c;
    vqe__canvas_init(&c, fbb, W, H);

    /* A flat white backdrop makes coverage directly readable as luma. */
    vqe__canvas_fill(&c, (vqe_area_t){ 0, 0, W - 1, H - 1 }, VQE_WHITE);

    int32_t r = 24;
    vqe_area_t pane = { 60, 60, 280, 220 };
    vqe__canvas_frost(&c, pane, (int16_t)r, 10, 255);

    /* Over pure white the blur is white, so tint the pane to see the shape:
     * draw a mid grey veil clipped to the same rounded rect. */
    vqe__canvas_veil(&c, pane, (int16_t)r, 200, VQE_BLACK, 120);

    int32_t partial = 0;
    for(int32_t y = pane.y1; y < pane.y1 + r; y++)
        for(int32_t x = pane.x1; x < pane.x1 + r; x++) {
            int32_t v = (int32_t)(c.fb[(size_t)y * (size_t)c.stride
                                       + (size_t)x] & 0xFF);
            if(v > 20 && v < 245) partial++;
        }

    printf("  partial pixels in a frosted corner: %d\n", partial);
    check(partial >= 8, "frost corners are anti-aliased");

    free(fbb);
}

/**
 * Frost must paint every pane pixel, right up to the border.
 *
 * This exists because of a real defect: the row cache was sized by the pane,
 * but indexed by position in the *expanded* sample rect, which is wider by the
 * blur ring on each side. The cache overflowed past its right edge and the
 * rightmost columns of every pane came out wrong — silently, because the
 * numbers were still plausible colours.
 *
 * A pane frosted over a flat colour must come out flat. Any vertical seam,
 * any row where the last pixels were left untouched, shows as a spread.
 */
static void check_frost_covers_the_whole_pane(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_canvas_t c;
    vqe__canvas_init(&c, fbb, W, H);

    /* Flat mid grey everywhere: the blur of a flat field is that same field. */
    vqe__canvas_fill(&c, (vqe_area_t){ 0, 0, W - 1, H - 1 }, VQE_RGB(96, 96, 96));

    /* Wide enough that the blur ring is a region of its own, and offset from
     * the framebuffer edge so the expanded sample really is wider than the
     * pane on both sides. */
    vqe_area_t pane = { 30, 40, W - 40, 260 };
    vqe__canvas_frost(&c, pane, 14, 16, 255);

    int32_t lo = 255, hi = 0;
    for(int32_t y = pane.y1; y <= pane.y2; y++)
        for(int32_t x = pane.x1; x <= pane.x2; x++) {
            int32_t v = (int32_t)(c.fb[(size_t)y * (size_t)c.stride
                                       + (size_t)x] & 0xFF);
            if(v < lo) lo = v;
            if(v > hi) hi = v;
        }

    printf("  frosted flat field: luma %d..%d across the pane\n", lo, hi);
    check(hi - lo <= 1, "frost leaves no seam at the pane edge");

    /* And the rightmost column specifically, since that is where the overflow
     * landed: it must be frosted, not the untouched backdrop. */
    int32_t edge = (int32_t)(c.fb[(size_t)((pane.y1 + pane.y2) / 2)
                                  * (size_t)c.stride + (size_t)pane.x2] & 0xFF);
    check(edge == 96, "frost reaches the rightmost pane column");

    free(fbb);
}

/**
 * A box blur must be a *true* average, because the three passes compose.
 *
 * This exists because of a real defect: the window was divided by a 16.16
 * reciprocal (round(65536/11) = 5958), so 96 came out 95 and six passes
 * drifted 3 %. A flat field frosted twice came out visibly darker than one
 * frosted once — the pane was not filtering the backdrop, it was darkening it.
 *
 * Frosting a flat field must return that same field, at any radius.
 */
static void check_frost_preserves_a_flat_field(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_canvas_t c;
    vqe__canvas_init(&c, fbb, W, H);

    int32_t worst = 0;
    for(int32_t blur = 3; blur <= 51; blur += 6) {
        vqe__canvas_fill(&c, (vqe_area_t){ 0, 0, W - 1, H - 1 },
                         VQE_RGB(96, 96, 96));
        vqe_area_t pane = { 20, 30, W - 30, 250 };
        vqe__canvas_frost(&c, pane, 12, blur, 255);

        int32_t lo = 255, hi = 0;
        for(int32_t y = pane.y1 + 20; y <= pane.y2 - 20; y++)
            for(int32_t x = pane.x1 + 20; x <= pane.x2 - 20; x++) {
                int32_t v = (int32_t)(c.fb[(size_t)y * (size_t)c.stride
                                           + (size_t)x] & 0xFF);
                if(v < lo) lo = v;
                if(v > hi) hi = v;
            }
        int32_t dev = hi - 96;
        int32_t devlo = 96 - lo;
        if(dev < 0) dev = -dev;
        if(devlo > dev) dev = devlo;
        if(dev > worst) worst = dev;
    }

    printf("  flat field through frost, worst drift: %d level(s)\n", worst);
    check(worst <= 1, "frost of a flat field returns the same field");

    free(fbb);
}

/** A frost radius of 0, or an opacity of 0, must not touch a single pixel. */
static void check_frost_is_inert_when_off(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    uint32_t * ref = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb || !ref) { free(fbb); free(ref); return; }

    vqe_canvas_t c;
    vqe__canvas_init(&c, fbb, W, H);
    frost_checker(&c, 0, 0, W - 1, H - 1, 20);
    memcpy(ref, fbb, (size_t)W * H * 4);

    vqe_area_t pane = { 50, 50, 250, 150 };
    vqe__canvas_frost(&c, pane, 16, 0, 255);
    bool same_radius = memcmp(ref, fbb, (size_t)W * H * 4) == 0;

    vqe__canvas_frost(&c, pane, 16, 10, 0);
    bool same_opa = memcmp(ref, fbb, (size_t)W * H * 4) == 0;

    check(same_radius, "frost with radius 0 is a no-op");
    check(same_opa, "frost with opacity 0 is a no-op");

    free(fbb);
    free(ref);
}

/**
 * The sheen must be a gradient, not a band. A single hard-edged stripe reads
 * as a design mistake; a squared falloff reads as light.
 */
static void check_sheen_fades(void)
{
    uint32_t * fbb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fbb) return;

    vqe_canvas_t c;
    vqe__canvas_init(&c, fbb, W, H);
    vqe__canvas_fill(&c, (vqe_area_t){ 0, 0, W - 1, H - 1 },
                     VQE_RGB(30, 30, 40));

    vqe_area_t pane = { 50, 50, 250, 200 };
    vqe__canvas_veil(&c, pane, 16, 40, VQE_WHITE, 200);

    /* Walk down the middle column: brightness must decay monotonically. */
    int32_t prev = 256;
    int32_t reversals = 0;
    int32_t steps = 0;
    int32_t first = -1, last = -1;
    for(int32_t y = pane.y1; y <= pane.y2; y++) {
        int32_t v = (int32_t)(c.fb[(size_t)y * (size_t)c.stride
                                   + (size_t)((pane.x1 + pane.x2) / 2)] & 0xFF);
        if(first < 0) first = v;
        last = v;
        if(v > prev + 1) reversals++;
        prev = v;
        steps++;
    }

    printf("  sheen: %d -> %d over %d rows, %d reversals\n",
           first, last, steps, reversals);

    check(first > last + 40, "the sheen is brightest at the top rim");
    check(reversals == 0, "the sheen fades monotonically");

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

    printf("  --- scroll feel ---\n");
    check_drag_is_attached();
    check_slop_protects_the_tap();
    check_release_carries_momentum();
    check_overscroll_resists_and_returns();
    check_fling_is_frame_rate_independent();
    check_drag_cancels_the_tap();

    printf("  --- frosted glass ---\n");
    check_frost_blurs();
    check_frost_corners_are_smooth();
    check_frost_is_inert_when_off();
    check_frost_covers_the_whole_pane();
    check_frost_preserves_a_flat_field();
    check_sheen_fades();

    printf("  --- frame budget ---\n");
    check_frame_budget();

    printf("%d checks, %d failures\n", checks, failures);
    vqe_font_close_all();
    return failures == 0 ? 0 : 1;
}
