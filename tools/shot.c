/**
 * @file shot.c
 * @brief Headless render harness on the VQE engine: one PNG per skin plus a
 *        tall component catalogue.
 */

#include "vqg/vqg.h"
#include "vqg/vqg_node.h"
#include "vqg/vqg_paint.h"
#include "vqg/vqg_skin.h"
#include "vqg/vqg_kit.h"
#include "vqg/vqg_view.h"

#include "vqe_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "png_write.h"

/*============================================================================
 * DISPLAY
 *===========================================================================*/

#define W 720
#define H 1280

static vqe_display_t * s_disp;
static uint32_t      * s_fb;

static bool paint_backdrop(void * user, vqe_canvas_t * canvas);

static void display_setup(void)
{
    s_fb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!s_fb) { fprintf(stderr, "oom\n"); exit(1); }

    s_disp = vqe_display_create(W, H, s_fb);
    if(!s_disp) { fprintf(stderr, "display\n"); exit(1); }

    vqe_display_set_backdrop(s_disp, paint_backdrop, NULL);
}

/*============================================================================
 * PNG EXPORT
 *===========================================================================*/

static bool export_png(const char * path)
{
    vqe_display_refresh(s_disp);

    uint8_t * rgb = (uint8_t *)malloc((size_t)W * H * 3);
    if(!rgb) return false;

    for(size_t i = 0; i < (size_t)W * H; i++) {
        uint32_t px = s_fb[i];
        rgb[i * 3 + 0] = (uint8_t)((px >> 16) & 0xFF);
        rgb[i * 3 + 1] = (uint8_t)((px >> 8) & 0xFF);
        rgb[i * 3 + 2] = (uint8_t)(px & 0xFF);
    }

    bool ok = png_write_rgb(path, rgb, W, H);
    free(rgb);
    return ok;
}

static bool export_tall(const char * path, vqg_node_t * page, int32_t content)
{
    if(!page || content <= 0) return false;
    if(content > 8000) content = 8000;

    const int32_t view = H;
    size_t total = (size_t)W * (size_t)content;
    uint8_t * rgb = (uint8_t *)malloc(total * 3);
    if(!rgb) return false;

    vqg_color_t bg = vqg_color_of(VQG_ROLE_CANVAS);
    for(size_t i = 0; i < total; i++) {
        rgb[i * 3 + 0] = bg.r;
        rgb[i * 3 + 1] = bg.g;
        rgb[i * 3 + 2] = bg.b;
    }

    page->scroll_y = 0;
    vqe_display_refresh(s_disp);

    /* Children are clipped to the page's content box, so a frame shows
       only (H - pads) rows of content. Step by that span, not by H, or a
       blank band appears at every chunk seam. */
    int32_t pad_t = page->style.pad_top;
    int32_t pad_b = page->style.pad_bottom;
    int32_t span = view - pad_t - pad_b;
    if(span < 1) span = view;

    int32_t covered = 0;
    while(covered < content) {
        int32_t scroll = covered;
        page->scroll_y = scroll;
        vqe_display_refresh(s_disp);

        /* The layout may clamp the scroll; copy what the frame shows. */
        scroll = page->scroll_y;
        int32_t end = scroll + span;
        if(end > content) end = content;
        if(end <= covered) break;

        for(int32_t row = covered; row < end; row++) {
            int32_t src_row = pad_t + (row - scroll);
            if(src_row < pad_t || src_row >= view - pad_b) continue;
            uint32_t * src = s_fb + (size_t)src_row * W;
            uint8_t  * d   = rgb + (size_t)row * W * 3;
            for(int32_t x = 0; x < W; x++) {
                uint32_t px = src[x];
                d[x * 3 + 0] = (uint8_t)((px >> 16) & 0xFF);
                d[x * 3 + 1] = (uint8_t)((px >> 8) & 0xFF);
                d[x * 3 + 2] = (uint8_t)(px & 0xFF);
            }
        }
        covered = end;
    }

    page->scroll_y = 0;
    vqe_display_refresh(s_disp);

    bool ok = png_write_rgb(path, rgb, W, content);
    free(rgb);
    return ok;
}

/*============================================================================
 * DEMO CONTENT
 *===========================================================================*/

typedef struct {
    vqg_gauge_kit_t gauge;
    vqg_trend_kit_t trend;
    vqg_stat_kit_t  stat_a;
    vqg_stat_kit_t  stat_b;
} demo_refs_t;

static demo_refs_t g_refs;

static void gauge_repaint(vqg_node_t * node, void * user)
{
    (void)node;
    vqg_gauge_kit_t * kit = (vqg_gauge_kit_t *)user;
    if(!kit || !kit->arc) return;

    int32_t size = kit->arc->w;
    int32_t w = size >= 140 ? vqg_metric(VQG_STROKE_THICK) * 4 : 10;

    kit->arc->style.border_w = (int16_t)w;
    kit->arc->style.track = vqg_color_of(VQG_ROLE_SURFACE_LO);
    kit->arc->style.accent = vqg_color_of(VQG_ROLE_ACCENT);
}

static void trend_repaint(vqg_node_t * node, void * user)
{
    vqg_trend_kit_t * kit = (vqg_trend_kit_t *)user;
    if(!kit || !kit->chart) return;

    kit->chart->style.accent = vqg_color_of(VQG_ROLE_ACCENT);
    kit->chart->style.track = vqg_color_of(VQG_ROLE_HAIRLINE);
}

/**
 * Paint a vivid background wash below the sheet.
 *
 * Glass is only legible as glass if you can see *through* it to something with
 * structure. A pale wash does not qualify: every pane frosts it to the same
 * near-white, and the effect disappears. So the backdrop here is deliberately
 * bold — a diagonal colour field with large soft blooms and a fine grid — which
 * gives the frosted panes something to diffuse and makes the panes visibly
 * differ from each other.
 *
 * Installed as a backdrop hook, so it runs after the clear and before the tree.
 * Opaque skins never call it.
 */
static bool paint_backdrop(void * user, vqe_canvas_t * canvas)
{
    (void)user;

    const vqg_skin_t * skin = vqg_skin_current();
    if(!skin || skin->shape.glass <= 0) return false;

    vqg_color_t base = vqg_color_of(VQG_ROLE_CANVAS);
    vqg_color_t a = vqg_color_of(VQG_ROLE_ACCENT);
    vqg_color_t b = vqg_color_of(VQG_ROLE_INFO);
    vqg_color_t c = vqg_color_of(VQG_ROLE_NEGATIVE);
    vqg_color_t w = vqg_color_of(VQG_ROLE_POSITIVE);

    vqe_area_t all = { 0, 0, W - 1, H - 1 };
    vqe__canvas_fill(canvas, all, base);

    /* A diagonal field built from wide bands, so the page has a direction
     * instead of a flat average. */
    for(int32_t y = 0; y < H; y += 4) {
        for(int32_t x = 0; x < W; x += 4) {
            float t = (float)(x + y) / (float)(W + H);
            vqe_color_t tint = t < 0.35f ? a : (t < 0.7f ? b : c);
            int32_t band = (int32_t)(t * 10.0f);
            uint8_t opa = (uint8_t)(46 + band * 7);
            vqe__canvas_rect(canvas, (vqe_area_t){ x, y, x + 3, y + 3 },
                             0, tint, opa);
        }
    }

    /* Large saturated blooms. These are what the panes will show as soft
     * colour, and what makes two panes over different parts of the page look
     * like two different pieces of glass. */
    struct { int32_t x, y, r; vqe_color_t tint; uint8_t opa; } blobs[] = {
        { W * 14 / 100, H *  4 / 100, W * 48 / 100, a, 190 },
        { W * 96 / 100, H * 26 / 100, W * 44 / 100, b, 165 },
        { W * 22 / 100, H * 88 / 100, W * 52 / 100, c, 125 },
        { W * 86 / 100, H * 70 / 100, W * 34 / 100, w, 120 },
        { W * 52 / 100, H * 46 / 100, W * 30 / 100, b,  95 },
    };

    for(size_t i = 0; i < sizeof(blobs) / sizeof(blobs[0]); i++)
        vqe__canvas_circle(canvas, blobs[i].x, blobs[i].y, blobs[i].r,
                           blobs[i].tint, blobs[i].opa);

    return true;
}

/**
 * A screen frame: status strip on the canvas, top app bar with a back
 * affordance, a page body, and a bottom navigation bar. The body is a normal
 * page so the chrome reads at the scale it will be used.
 */
static void build_chrome(void)
{
    vqg_sheet_t * sheet = vqg_sheet_current();
    vqg_node_column(sheet, 0);

    vqg_kit_status(sheet, "9:41", "100%", 0);
    vqg_kit_topbar(sheet, "Instances", "<");

    vqg_node_t * body = vqg_node_new(sheet);
    vqg_node_grow(body, true);
    vqg_node_width(body, VQG_PCT(100));
    vqg_node_pad(body, vqg_gap(VQG_GAP_MD));
    vqg_node_pad_hor(body, vqg_metric(VQG_MARGIN));
    vqg_node_column(body, vqg_gap(VQG_GAP_LG));

    vqg_card_view_t card = vqg_card_new(body, "eu-west-1", "HEALTHY",
                                        VQG_TONE_POSITIVE);
    vqg_list_view_t list = vqg_list_new(card.body, NULL, "No instances.");
    vqg_list_add(&list, "1", "checkout-api", "4 replicas", "RUNNING",
                 VQG_TONE_POSITIVE);
    vqg_list_add(&list, "2", "orders-db", "primary", "IDLE",
                 VQG_TONE_CAUTION);

    vqg_node_t * actions = vqg_node_new(body);
    vqg_node_width(actions, VQG_PCT(100));
    vqg_node_height(actions, VQG_FIT_CONTENT);
    vqg_node_row(actions, vqg_gap(VQG_GAP_SM));
    vqg_button_new(actions, "+", "Scale", VQG_ACTION_SOLID, VQG_TONE_ACCENT);
    vqg_button_new(actions, NULL, "Drain", VQG_ACTION_OUTLINE,
                   VQG_TONE_NEUTRAL);

    vqg_bottomtab_kit_t bt = vqg_kit_bottomtab(sheet, 3);
    vqg_kit_tab_add(&bt, 0, "o", "Fleet", NULL, NULL);
    vqg_kit_tab_add(&bt, 1, "=", "Logs", NULL, NULL);
    vqg_kit_tab_add(&bt, 2, "@", "Me", NULL, NULL);
    vqg_kit_bottomtab_select(&bt, 0);
}

static void build_dashboard(void)
{
    const int32_t pad = vqg_gap(VQG_GAP_LG);

    vqg_sheet_t * sheet = vqg_sheet_current();
    vqg_node_pad(sheet, pad);
    vqg_node_column(sheet, vqg_gap(VQG_GAP_LG));

    vqg_header_kit_t head = vqg_kit_header(sheet, "FLEET / LIVE", "VQGraphies",
                                           "SYNCED", VQG_TONE_POSITIVE);
    vqg_node_nip(head.root, 0);

    vqg_node_t * segs = vqg_kit_segments(sheet, 3, vqg_gap(VQG_GAP_XS));
    vqg_kit_segment(segs, "Overview", true);
    vqg_kit_segment(segs, "Signals", false);
    vqg_kit_segment(segs, "Alerts", false);

    vqg_node_t * stats = vqg_node_new(sheet);
    vqg_node_width(stats, VQG_PCT(100));
    vqg_node_height(stats, VQG_FIT_CONTENT);
    vqg_node_row(stats, vqg_gap(VQG_GAP_MD));

    g_refs.stat_a = vqg_kit_stat(stats, "ACTIVE NODES", "1,284", "+12.4%",
                                 VQG_TONE_POSITIVE);
    vqg_node_grow(g_refs.stat_a.root, true);

    g_refs.stat_b = vqg_kit_stat(stats, "LATENCY P95", "38 ms", "-4.1%",
                                 VQG_TONE_ACCENT);
    vqg_node_grow(g_refs.stat_b.root, true);

    vqg_node_t * trend_panel = vqg_node_surface(sheet, VQG_DEPTH_RAISED);
    vqg_node_width(trend_panel, VQG_PCT(100));
    vqg_node_height(trend_panel, VQG_FIT_CONTENT);
    vqg_node_column(trend_panel, vqg_gap(VQG_GAP_SM));

    vqg_node_t * trend_head = vqg_node_new(trend_panel);
    vqg_node_width(trend_head, VQG_PCT(100));
    vqg_node_height(trend_head, VQG_FIT_CONTENT);
    vqg_node_flow(trend_head, VQG_FLOW_ROW, VQG_ALIGN_BETWEEN,
                  VQG_ALIGN_CENTER, 0);
    vqg_node_text(trend_head, "Throughput", VQG_TYPE_LABEL);
    vqg_node_chip(trend_head, "60 s", VQG_TONE_NEUTRAL);

    g_refs.trend = vqg_kit_trend(trend_panel, 24, 0, 120, VQG_TONE_ACCENT);

    static const int32_t seed[24] = {
        42, 51, 48, 63, 58, 66, 74, 69, 81, 77, 88, 92,
        85, 79, 91, 97, 103, 96, 108, 112, 104, 99, 111, 118
    };
    vqg_kit_trend_fill(&g_refs.trend, seed, 24);
    vqg_node_on_repaint(g_refs.trend.chart, trend_repaint, &g_refs.trend);

    vqg_node_t * duo = vqg_node_new(sheet);
    vqg_node_width(duo, VQG_PCT(100));
    vqg_node_height(duo, VQG_FIT_CONTENT);
    vqg_node_row(duo, vqg_gap(VQG_GAP_MD));

    vqg_node_t * gauge_card = vqg_node_surface(duo, VQG_DEPTH_RAISED);
    vqg_node_width(gauge_card, VQG_PCT(42));
    vqg_node_height(gauge_card, VQG_FIT_CONTENT);
    vqg_node_flow(gauge_card, VQG_FLOW_COLUMN, VQG_ALIGN_CENTER,
                  VQG_ALIGN_CENTER, vqg_gap(VQG_GAP_XS));

    vqg_node_text(gauge_card, "Uptime", VQG_TYPE_CAPTION);
    g_refs.gauge = vqg_kit_gauge(gauge_card, 132, "30 days");
    vqg_kit_gauge_set(&g_refs.gauge, 87, "87%");
    vqg_node_on_repaint(gauge_card, gauge_repaint, &g_refs.gauge);

    vqg_node_t * rows_panel = vqg_kit_panel(duo, "Regions");
    vqg_node_width(rows_panel, VQG_PCT(56));
    vqg_node_height(rows_panel, VQG_FIT_CONTENT);

    vqg_kit_row(rows_panel, "Oregon", "us-west-2", "OK", VQG_TONE_POSITIVE);
    vqg_kit_row(rows_panel, "Dublin", "eu-west-1", "DEGRADED", VQG_TONE_CAUTION);
    vqg_kit_row(rows_panel, "Osaka", "ap-northeast-3", "OK", VQG_TONE_POSITIVE);

    vqg_node_t * meter_panel = vqg_node_surface(sheet, VQG_DEPTH_RAISED);
    vqg_node_width(meter_panel, VQG_PCT(100));
    vqg_node_height(meter_panel, VQG_FIT_CONTENT);
    vqg_node_column(meter_panel, vqg_gap(VQG_GAP_SM));

    vqg_node_t * meter_head = vqg_node_new(meter_panel);
    vqg_node_width(meter_head, VQG_PCT(100));
    vqg_node_height(meter_head, VQG_FIT_CONTENT);
    vqg_node_flow(meter_head, VQG_FLOW_ROW, VQG_ALIGN_BETWEEN,
                  VQG_ALIGN_CENTER, 0);
    vqg_node_text(meter_head, "Capacity", VQG_TYPE_LABEL);
    vqg_node_text(meter_head, "68%", VQG_TYPE_LABEL);

    vqg_node_t * meter = vqe_bar(meter_panel);
    vqg_node_width(meter, VQG_PCT(100));
    vqg_node_height(meter, 10);
    vqe_node_set_range(meter, 0, 100);
    vqe_node_set_value(meter, 68);
    vqg_paint_meter(meter, VQG_TONE_ACCENT);

    vqg_node_t * actions = vqg_node_new(sheet);
    vqg_node_width(actions, VQG_PCT(100));
    vqg_node_height(actions, VQG_FIT_CONTENT);
    vqg_node_row(actions, vqg_gap(VQG_GAP_SM));

    vqg_node_action(actions, "Deploy", VQG_ACTION_SOLID, VQG_TONE_ACCENT);
    vqg_node_action(actions, "Rollback", VQG_ACTION_OUTLINE, VQG_TONE_NEUTRAL);
    vqg_node_action(actions, "Docs", VQG_ACTION_GHOST, VQG_TONE_NEUTRAL);
}

/*============================================================================
 * COMPONENT CATALOGUE
 *===========================================================================*/

typedef struct {
    vqg_textbox_view_t name;
    vqg_textbox_view_t secret;
    vqg_picker_view_t  region;
    vqg_toggle_view_t  alarms;
    vqg_check_view_t   terms;
    vqg_slide_view_t   threshold;
    vqg_list_view_t    fleet;
    vqg_row_view_t     row_eu;
} catalogue_refs_t;

static catalogue_refs_t g_cat;

static void build_catalogue(void)
{
    const int32_t pad = vqg_gap(VQG_GAP_LG);

    vqg_sheet_t * sheet = vqg_sheet_current();
    vqg_node_pad(sheet, pad);
    vqg_node_column(sheet, vqg_gap(VQG_GAP_LG));
    vqg_node_scrolls(sheet, true);

    vqg_node_t * head = vqg_node_new(sheet);
    vqg_node_width(head, VQG_PCT(100));
    vqg_node_height(head, VQG_FIT_CONTENT);
    vqg_node_flow(head, VQG_FLOW_ROW, VQG_ALIGN_BETWEEN, VQG_ALIGN_CENTER, 0);

    vqg_node_t * head_text = vqg_node_new(head);
    vqg_node_width(head_text, VQG_FIT_CONTENT);
    vqg_node_height(head_text, VQG_FIT_CONTENT);
    vqg_node_column(head_text, 0);
    vqg_node_text(head_text, "Components", VQG_TYPE_DISPLAY);
    vqg_node_text(head_text, "vqg_view.h - every control, one skin",
                  VQG_TYPE_CAPTION);

    vqg_avatar_new(head, "VQ", 48, VQG_TONE_ACCENT);

    vqg_card_view_t id_card = vqg_card_new(sheet, "Identity", "LIVE",
                                           VQG_TONE_POSITIVE);

    vqg_node_t * people = vqg_node_new(id_card.body);
    vqg_node_width(people, VQG_PCT(100));
    vqg_node_height(people, VQG_FIT_CONTENT);
    vqg_node_row(people, vqg_gap(VQG_GAP_MD));

    vqg_avatar_new(people, "AK", 40, VQG_TONE_ACCENT);
    vqg_avatar_new(people, "MJ", 40, VQG_TONE_INFO);
    vqg_avatar_new(people, "TS", 40, VQG_TONE_POSITIVE);

    vqg_node_t * badge_stack = vqg_node_new(people);
    vqg_node_grow(badge_stack, true);
    vqg_node_height(badge_stack, VQG_FIT_CONTENT);
    vqg_node_flow(badge_stack, VQG_FLOW_ROW, VQG_ALIGN_START, VQG_ALIGN_CENTER,
                  vqg_gap(VQG_GAP_XS));

    vqg_badge_new(badge_stack, "OWNER", VQG_TONE_ACCENT);
    vqg_badge_new(badge_stack, "ON-CALL", VQG_TONE_CAUTION);

    vqg_card_view_t form = vqg_card_new(sheet, "Provisioning", NULL,
                                        VQG_TONE_NEUTRAL);

    g_cat.name = vqg_textbox_new(form.body, "SERVICE NAME", "e.g. checkout-api",
                                 "^", NULL, false);
    vqg_textbox_set_text(&g_cat.name, "checkout-api");

    g_cat.secret = vqg_textbox_new(form.body, "API KEY", "paste a token",
                                   "*", "rotates 30d", false);
    vqg_textbox_mask(&g_cat.secret, true);

    vqg_textbox_view_t bad = vqg_textbox_new(form.body, "REGION", "pick one",
                                             NULL, NULL, false);
    vqg_textbox_set_text(&bad, "eu-central-9");
    vqg_textbox_set_invalid(&bad, true);

    g_cat.region = vqg_picker_new(form.body, "TARGET REGION",
                                  "us-west-2\nus-east-1\neu-west-1\n"
                                  "ap-northeast-3\nsa-east-1");
    vqg_picker_choose(&g_cat.region, 2);

    vqg_textbox_view_t notes = vqg_textbox_new(form.body, "DEPLOY NOTES",
                                               "what changed?", NULL, NULL, true);
    vqg_textbox_set_text(&notes, "Rolls out the new edge pool.\n"
                                 "Watch p95 for ten minutes.");

    vqg_divider_new(form.body);

    g_cat.alarms = vqg_toggle_new(form.body, "Page on failure",
                                  "Notify the on-call rota", true);
    g_cat.terms = vqg_check_new(form.body, "I understand this rolls back v2",
                                false);

    vqg_card_view_t tuning = vqg_card_new(sheet, "Autoscale", "MANUAL",
                                          VQG_TONE_NEUTRAL);

    g_cat.threshold = vqg_slide_new(tuning.body, "CPU THRESHOLD", 0, 100, 72);
    vqg_slide_new(tuning.body, "MEMORY THRESHOLD", 0, 100, 45);

    vqg_meter_view_t disk = vqg_meter_new(tuning.body, "DISK USED", 0, 100, 64,
                                          VQG_TONE_CAUTION);
    (void)disk;

    vqg_picker_view_t strategy = vqg_picker_new(tuning.body, "STRATEGY",
                                                "Step\nLinear\nAggressive");
    (void)strategy;

    g_cat.fleet = vqg_list_new(sheet, "Fleet", "No nodes enrolled yet.");

    vqg_list_add(&g_cat.fleet, "01", "edge-oregon-1", "us-west-2 / 12 pods",
                 "OK", VQG_TONE_POSITIVE);
    g_cat.row_eu = vqg_list_add(&g_cat.fleet, "02", "edge-dublin-4",
                                "eu-west-1 / 8 pods", "DEGRADED",
                                VQG_TONE_CAUTION);
    vqg_list_add(&g_cat.fleet, "03", "edge-osaka-2", "ap-northeast-3 / 5 pods",
                 "OK", VQG_TONE_POSITIVE);
    vqg_list_add(&g_cat.fleet, "04", "edge-saopaulo-1", "sa-east-1 / 3 pods",
                 "OK", VQG_TONE_POSITIVE);

    vqg_row_mark(&g_cat.row_eu, true);

    vqg_card_view_t actions = vqg_card_new(sheet, "Actions", NULL,
                                           VQG_TONE_NEUTRAL);
    vqg_node_pad(actions.body, 0);
    vqg_node_pad_hor(actions.body, vqg_gap(VQG_GAP_LG));

    vqg_node_t * btn_a = vqg_node_new(actions.body);
    vqg_node_width(btn_a, VQG_PCT(100));
    vqg_node_height(btn_a, VQG_FIT_CONTENT);
    vqg_node_flow(btn_a, VQG_FLOW_ROW, VQG_ALIGN_START, VQG_ALIGN_CENTER,
                  vqg_gap(VQG_GAP_SM));

    vqg_button_new(btn_a, "^", "Deploy", VQG_ACTION_SOLID, VQG_TONE_ACCENT);
    vqg_button_new(btn_a, NULL, "Rollback", VQG_ACTION_OUTLINE,
                   VQG_TONE_NEUTRAL);

    vqg_button_view_t scale = vqg_button_new(btn_a, "+", "Scale",
                                             VQG_ACTION_GHOST, VQG_TONE_NEUTRAL);
    vqg_button_set_enabled(&scale, false);

    vqg_node_t * btn_b = vqg_node_new(actions.body);
    vqg_node_width(btn_b, VQG_PCT(100));
    vqg_node_height(btn_b, VQG_FIT_CONTENT);
    vqg_node_flow(btn_b, VQG_FLOW_ROW, VQG_ALIGN_START, VQG_ALIGN_CENTER,
                  vqg_gap(VQG_GAP_SM));

    vqg_button_new(btn_b, NULL, "Destroy", VQG_ACTION_SOLID, VQG_TONE_NEGATIVE);
    vqg_button_new(btn_b, NULL, "Drain", VQG_ACTION_OUTLINE, VQG_TONE_CAUTION);

    vqg_node_t * footer = vqg_card_footer(&actions);
    vqg_button_new(footer, NULL, "Apply", VQG_ACTION_SOLID, VQG_TONE_ACCENT);

    vqg_node_t * stage = vqg_node_new(sheet);
    vqg_node_width(stage, VQG_PCT(100));
    vqg_node_height(stage, VQG_FIT_CONTENT);
    vqg_node_pad_hor(stage, vqg_gap(VQG_GAP_XL));

    vqg_dialog_view_t confirm = vqg_dialog_new(stage, "Roll back to v2?",
                                               "This removes 3 replica sets and "
                                               "returns traffic to the previous build.");
    vqg_dialog_action(&confirm, "Keep v3", VQG_ACTION_OUTLINE, VQG_TONE_NEUTRAL);
    vqg_dialog_action(&confirm, "Roll back", VQG_ACTION_SOLID, VQG_TONE_NEGATIVE);
}

/*============================================================================
 * DEBUG + MAIN
 *===========================================================================*/

static const char * kind_name(vqe_node_t * n)
{
    switch(n->kind) {
        case VQE_NODE_LABEL:    return "label";
        case VQE_NODE_BAR:      return "bar";
        case VQE_NODE_SLIDER:   return "slider";
        case VQE_NODE_SWITCH:   return "switch";
        case VQE_NODE_CHECKBOX: return "checkbox";
        case VQE_NODE_ARC:      return "arc";
        case VQE_NODE_CHART:    return "chart";
        case VQE_NODE_TEXTAREA: return "field";
        case VQE_NODE_PICKER:   return "picker";
        default:                return "node";
    }
}

static void dump_tree(vqe_node_t * node, int depth)
{
    printf("%*s%-8s %4d,%4d %4dx%-4d", depth * 2, "", kind_name(node),
           (int)node->x, (int)node->y, (int)node->w, (int)node->h);
    if(node->text[0]) printf("  \"%s\"", node->text);
    printf("\n");
    for(vqe_node_t * c = node->first; c; c = c->next) dump_tree(c, depth + 1);
}

int main(int argc, char ** argv)
{
    const char * outdir = (argc > 1) ? argv[1] : "out";
    const char * only   = (argc > 2) ? argv[2] : NULL;

    display_setup();
    vqg_begin();

    printf("VQGraphies %s on VQE\n", vqg_version());

    uint32_t n = vqg_skin_preset_count();

    for(uint32_t i = 0; i < n; i++) {
        const vqg_skin_t * skin = vqg_skin_preset_at(i);
        if(only && strcmp(only, skin->name) != 0) continue;

        vqg_sheet_t * sheet = vqg_sheet_new();
        vqg_sheet_present(sheet);
        vqe_display_set_root(s_disp, sheet);

        vqg_skin_wear_skin(skin);
        build_dashboard();
        vqe_display_refresh(s_disp);

        if(getenv("VQG_DEBUG")) {
            printf("---- tree for %s ----\n", skin->name);
            dump_tree(sheet, 0);
        }

        char path[512];
        snprintf(path, sizeof(path), "%s/%s.png", outdir, skin->name);

        if(export_png(path)) printf("  %-10s -> %s\n", skin->name, path);
        else fprintf(stderr, "  %-10s FAILED\n", skin->name);

        vqg_sheet_dismiss(sheet);
    }

    /* Runtime re-skin: one tree, two exports. */
    vqg_sheet_t * live = vqg_sheet_new();
    vqg_sheet_present(live);
    vqe_display_set_root(s_disp, live);
    vqg_skin_wear("aurora");
    build_dashboard();
    vqe_display_refresh(s_disp);
    if(export_png("out/before_switch.png")) printf("  switched-from aurora\n");

    vqg_skin_wear("terminal");
    vqe_display_refresh(s_disp);
    if(export_png("out/after_switch.png")) printf("  switched-to   terminal\n");
    vqg_sheet_dismiss(live);

    /* Component catalogue, one tall page per skin. */
    for(uint32_t i = 0; i < n; i++) {
        const vqg_skin_t * skin = vqg_skin_preset_at(i);
        if(only && strcmp(only, skin->name) != 0) continue;

        vqg_sheet_t * page = vqg_sheet_new();
        vqg_sheet_present(page);
        vqe_display_set_root(s_disp, page);
        vqg_skin_wear_skin(skin);
        build_catalogue();

        vqe_layout(page, W, H);
        int32_t content = page->content_h + page->style.pad_top
                          + page->style.pad_bottom + 8;
        if(content < H) content = H;

        if(getenv("VQG_DEBUG")) {
            printf("---- catalogue for %s (content %dpx) ----\n",
                   skin->name, (int)content);
            dump_tree(page, 0);
        }

        char path[512];
        snprintf(path, sizeof(path), "%s/components-%s.png", outdir, skin->name);

        if(export_tall(path, page, content))
            printf("  %-10s -> %s (%dpx)\n", skin->name, path, (int)content);
        else
            fprintf(stderr, "  %-10s catalogue FAILED\n", skin->name);

        vqg_sheet_dismiss(page);
    }

    /* Chrome: the three bars, one column, every skin. This is the scene that
     * shows whether the status strip, top app bar and bottom navigation line
     * up against the screen margin and read as one frame. */
    for(uint32_t i = 0; i < n; i++) {
        const vqg_skin_t * skin = vqg_skin_preset_at(i);
        if(only && strcmp(only, skin->name) != 0) continue;

        vqg_sheet_t * page = vqg_sheet_new();
        vqg_sheet_present(page);
        vqe_display_set_root(s_disp, page);
        vqg_skin_wear_skin(skin);
        build_chrome();

        vqe_layout(page, W, H);

        char path[512];
        snprintf(path, sizeof(path), "%s/chrome-%s.png", outdir, skin->name);
        if(export_png(path)) printf("  %-10s -> %s\n", skin->name, path);
        else fprintf(stderr, "  %-10s chrome FAILED\n", skin->name);

        vqg_sheet_dismiss(page);
    }

    vqe_display_free(s_disp);
    free(s_fb);
    vqe_font_close_all();
    return 0;
}
