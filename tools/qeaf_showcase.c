/**
 * @file qeaf_showcase.c
 * @brief Renders the QEAF component library in light and dark themes.
 */

#include "qeaf/qeaf.h"
#include "vqe.h"
#include "png_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static void noop(void * user) { (void)user; }

static vqe_node_t * new_page(int w, int h)
{
    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = w;
    page->style.h = h;
    page->style.bg = qeaf_theme()->canvas;
    page->style.bg_opa = 255;
    page->style.pad_top = page->style.pad_right = 24;
    page->style.pad_bottom = page->style.pad_left = 24;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 14);
    return page;
}

static void section(vqe_node_t * page, const char * text)
{
    vqe_label(page, text, qeaf_font(12), qeaf_theme()->muted);
}

static void build_page(vqe_node_t * page)
{
    const qeaf_theme_t * t = qeaf_theme();
    int w = page->style.w;
    (void)w;

    qeaf_status_bar_t status = qeaf_status_bar(page, "9:41", "5G  100%");
    (void)status;

    qeaf_navigation_bar_t nav = qeaf_navigation_bar(page, "QEAFIVELS",
                                                    "<");
    qeaf_navigation_bar_on_back(&nav, noop, NULL);
    qeaf_navigation_bar_action(&nav, "?", noop, NULL);
    qeaf_navigation_bar_action(&nav, "@", noop, NULL);

    section(page, "BUTTONS / VARIANTS");
    vqe_node_t * row = vqe_node_new(page);
    vqe_node_set_flow(row, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_CENTER, 8);
    row->style.w_pct = 100;
    qeaf_button(row, "Primary", QEAF_VARIANT_PRIMARY, QEAF_SIZE_MD);
    qeaf_button(row, "Secondary", QEAF_VARIANT_SECONDARY, QEAF_SIZE_MD);
    qeaf_button(row, "Ghost", QEAF_VARIANT_GHOST, QEAF_SIZE_MD);
    qeaf_button(row, "Danger", QEAF_VARIANT_DANGER, QEAF_SIZE_MD);
    qeaf_icon_button(row, "+", QEAF_VARIANT_PRIMARY, QEAF_SIZE_MD);
    qeaf_icon_button(row, "*", QEAF_VARIANT_SECONDARY, QEAF_SIZE_MD);

    section(page, "BUTTONS / SIZES AND STATES");
    row = vqe_node_new(page);
    vqe_node_set_flow(row, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_CENTER, 8);
    row->style.w_pct = 100;

    qeaf_button_t sm = qeaf_button(row, "Small", QEAF_VARIANT_PRIMARY,
                                   QEAF_SIZE_SM);
    qeaf_button_t lg = qeaf_button(row, "Large", QEAF_VARIANT_PRIMARY,
                                   QEAF_SIZE_LG);
    qeaf_button_t act = qeaf_button(row, "Active", QEAF_VARIANT_SECONDARY,
                                    QEAF_SIZE_MD);
    qeaf_button_t foc = qeaf_button(row, "Focused", QEAF_VARIANT_SECONDARY,
                                    QEAF_SIZE_MD);
    qeaf_button_t dis = qeaf_button(row, "Disabled", QEAF_VARIANT_PRIMARY,
                                    QEAF_SIZE_MD);
    qeaf_button_t pre = qeaf_button(row, "Pressed", QEAF_VARIANT_PRIMARY,
                                    QEAF_SIZE_MD);
    qeaf_set_state(&act.base, QEAF_STATE_ACTIVE);
    qeaf_set_state(&foc.base, QEAF_STATE_FOCUSED);
    qeaf_set_state(&dis.base, QEAF_STATE_DISABLED);
    qeaf_set_state(&pre.base, QEAF_STATE_PRESSED);
    (void)sm; (void)lg;

    section(page, "SEARCH");
    qeaf_search_bar_t search = qeaf_search_bar(page, "Search components");
    qeaf_search_on_submit(&search, noop, NULL);
    vqe_node_set_text(search.field, "button");

    qeaf_notification_t note = qeaf_notification(page, "Build passed",
        "All 18 components compiled and checked.", QEAF_TONE_POSITIVE);
    (void)note;

    section(page, "CARD / PANEL");
    qeaf_card_t card = qeaf_card(page, "Deploy preview");
    vqe_label(card.body, "A card is an elevated block for one subject. "
              "It holds its own content and can be any width.",
              qeaf_font(13), t->muted);
    row = vqe_node_new(card.body);
    vqe_node_set_flow(row, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_CENTER, 8);
    qeaf_button(row, "Open", QEAF_VARIANT_PRIMARY, QEAF_SIZE_SM);
    qeaf_button(row, "Later", QEAF_VARIANT_GHOST, QEAF_SIZE_SM);

    qeaf_panel_t panel = qeaf_panel(page, "TEAM");
    qeaf_list_item_t li1 = qeaf_list_item(panel.body, "AK", "Ada Kim",
        "Design systems", "Owner");
    qeaf_list_item_t li2 = qeaf_list_item(panel.body, "MJ", "Mia Jones",
        "Platform", "On call");
    qeaf_list_item_t li3 = qeaf_list_item(panel.body, "TS", "Tom Sato",
        "Runtime", "Away");
    qeaf_list_item_on_tap(&li1, noop, NULL);
    qeaf_list_item_on_tap(&li2, noop, NULL);
    qeaf_list_item_on_tap(&li3, noop, NULL);

    section(page, "WIDGETS");
    row = vqe_node_new(page);
    vqe_node_set_flow(row, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 12);
    row->style.w_pct = 100;
    qeaf_widget_t w1 = qeaf_widget(row, "Requests", "48.2k",
                                   "+12% this week");
    qeaf_widget_t w2 = qeaf_widget(row, "Latency p95", "182 ms",
                                   "-8 ms since deploy");
    qeaf_set_grow(&w1.base, true);
    qeaf_set_grow(&w2.base, true);

    section(page, "APPLICATIONS");
    row = vqe_node_new(page);
    vqe_node_set_flow(row, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_START, 20);
    row->style.w_pct = 100;
    qeaf_app_icon_t app1 = qeaf_app_icon(row, "F", "Files",
                                         QEAF_TONE_ACCENT, QEAF_SIZE_MD);
    qeaf_app_icon_t app2 = qeaf_app_icon(row, "M", "Mail",
                                         QEAF_TONE_POSITIVE, QEAF_SIZE_MD);
    qeaf_app_icon_t app3 = qeaf_app_icon(row, "P", "Photos",
                                         QEAF_TONE_CAUTION, QEAF_SIZE_MD);
    qeaf_app_icon_t app4 = qeaf_app_icon(row, "S", "Settings",
                                         QEAF_TONE_NEUTRAL, QEAF_SIZE_MD);
    qeaf_app_icon_on_tap(&app1, noop, NULL);
    qeaf_app_icon_on_tap(&app2, noop, NULL);
    (void)app3; (void)app4;

    section(page, "VECTOR PATHS");
    row = vqe_node_new(page);
    vqe_node_set_flow(row, VQE_FLOW_ROW, VQE_ALIGN_START,
                      VQE_ALIGN_CENTER, 16);
    row->style.w_pct = 100;

    static vqe_path_t *star = NULL, *bolt = NULL, *heart = NULL;
    if(!star) {
        star = vqe_path_new();
        bolt = vqe_path_new();
        heart = vqe_path_new();
        vqe_path_parse(star, "M12 2 L15 9 L22 9 L16 14 L19 21 L12 17 "
                             "L5 21 L8 14 L2 9 L9 9 Z");
        vqe_path_parse(bolt, "M13 2 L4 14 L11 14 L10 22 L20 9 L13 9 Z");
        vqe_path_parse(heart, "M12 21 C4 15 2 9 6 5 C9 2 12 5 12 7 "
                              "C12 5 15 2 18 5 C22 9 20 15 12 21 Z");
    }
    vqe_node_t * p1 = vqe_path_node(row, star, 24, 24, t->caution);
    vqe_node_t * p2 = vqe_path_node(row, bolt, 24, 24, t->accent);
    vqe_node_t * p3 = vqe_path_node(row, heart, 24, 24, t->negative);
    p1->style.w = p1->style.h = 40;
    p2->style.w = p2->style.h = 40;
    p3->style.w = p3->style.h = 40;

    section(page, "CONTROLS");
    qeaf_card_t controls = qeaf_card(page, "Runtime limits");
    qeaf_slider_t slider = qeaf_slider(controls.body, "CPU share", 0, 100, 72);
    qeaf_slider_on_change(&slider, NULL, NULL);
    qeaf_switch_t sw = qeaf_switch(controls.body, "Auto scale", true);
    qeaf_switch_on_change(&sw, NULL, NULL);
    qeaf_checkbox_t cb = qeaf_checkbox(controls.body,
        "Roll back on failed health check", true);
    qeaf_checkbox_on_change(&cb, NULL, NULL);
    qeaf_progress_t pb = qeaf_progress(controls.body, "Disk used", 0, 100,
                                       64, QEAF_TONE_CAUTION);
    (void)pb;

    section(page, "QUICK ACTIONS");
    qeaf_list_item_t last = qeaf_list_item(page, "..", "View context menu",
        "Long press on a row in a real app", "");
    qeaf_list_item_on_tap(&last, noop, NULL);
}

static void render_page(const char * path, const qeaf_theme_t * theme,
                        int w, int h)
{
    uint32_t * fb = (uint32_t *)calloc((size_t)w * h, 4);
    vqe_display_t * disp = vqe_display_create(w, h, fb);
    qeaf_theme_use(theme);

    vqe_node_t * page = new_page(w, h);
    vqe_display_set_root(disp, page);
    build_page(page);
    vqe_layout(page, w, h);
    vqe_display_refresh(disp);
    vqe_tick(400);
    vqe_display_refresh(disp);
    save(path, fb, w, h);
    printf("  %s\n", path);
}

static void render_dialog(const char * path)
{
    const int w = 460, h = 720;
    uint32_t * fb = (uint32_t *)calloc((size_t)w * h, 4);
    vqe_display_t * disp = vqe_display_create(w, h, fb);
    qeaf_theme_t light = qeaf_theme_light();
    qeaf_theme_use(&light);

    vqe_node_t * page = new_page(w, h);
    vqe_display_set_root(disp, page);
    section(page, "DIALOG");
    qeaf_card_t card = qeaf_card(page, "Behind the modal");
    vqe_label(card.body, "The dialog opens above the page and blocks it.",
              qeaf_font(13), qeaf_theme()->muted);

    qeaf_dialog_t d = qeaf_dialog(page, "Roll back to v2?",
        "This removes 3 replica sets and returns traffic to the previous "
        "build. Active sessions are drained first.");
    qeaf_dialog_action(&d, "Keep v3", QEAF_VARIANT_SECONDARY, noop, NULL);
    qeaf_dialog_action(&d, "Roll back", QEAF_VARIANT_DANGER, noop, NULL);

    vqe_layout(page, w, h);
    vqe_display_refresh(disp);
    vqe_tick(400);
    vqe_display_refresh(disp);
    save(path, fb, w, h);
    printf("  %s\n", path);
}

static void render_sheet(const char * path)
{
    const int w = 460, h = 720;
    uint32_t * fb = (uint32_t *)calloc((size_t)w * h, 4);
    vqe_display_t * disp = vqe_display_create(w, h, fb);
    qeaf_theme_t dark = qeaf_theme_dark();
    qeaf_theme_use(&dark);

    vqe_node_t * page = new_page(w, h);
    vqe_display_set_root(disp, page);
    section(page, "BOTTOM SHEET");
    qeaf_card_t card = qeaf_card(page, "Node detail");
    vqe_label(card.body, "A sheet rises from the bottom for short tasks.",
              qeaf_font(13), qeaf_theme()->muted);

    qeaf_bottom_sheet_t s = qeaf_bottom_sheet(page, "Choose a region");
    qeaf_list_item(s.body, "01", "eu-west-1", "Dublin", "12 ms");
    qeaf_list_item(s.body, "02", "us-west-2", "Oregon", "38 ms");
    qeaf_list_item(s.body, "03", "ap-northeast-3", "Osaka", "64 ms");
    qeaf_progress_t p = qeaf_progress(s.body, "Quota used", 0, 100, 46,
                                      QEAF_TONE_ACCENT);
    (void)p;

    vqe_layout(page, w, h);
    vqe_display_refresh(disp);
    vqe_tick(400);
    vqe_display_refresh(disp);
    save(path, fb, w, h);
    printf("  %s\n", path);
}

static void render_menu(const char * path)
{
    const int w = 460, h = 720;
    uint32_t * fb = (uint32_t *)calloc((size_t)w * h, 4);
    vqe_display_t * disp = vqe_display_create(w, h, fb);
    qeaf_theme_t light = qeaf_theme_light();
    qeaf_theme_use(&light);

    vqe_node_t * page = new_page(w, h);
    vqe_display_set_root(disp, page);
    section(page, "CONTEXT MENU");
    qeaf_panel_t panel = qeaf_panel(page, "EDGE NODE");
    qeaf_list_item(panel.body, "01", "edge-dublin-4", "eu-west-1", "OK");
    qeaf_list_item(panel.body, "02", "edge-osaka-2", "ap-northeast-3", "OK");

    qeaf_context_menu_t m = qeaf_context_menu(page, 176, 250);
    qeaf_context_item(&m, "Open logs", QEAF_TONE_NEUTRAL, noop, NULL);
    qeaf_context_item(&m, "Restart node", QEAF_TONE_NEUTRAL, noop, NULL);
    qeaf_context_item(&m, "Drain traffic", QEAF_TONE_CAUTION, noop, NULL);
    qeaf_context_item(&m, "Remove node", QEAF_TONE_NEGATIVE, noop, NULL);

    vqe_layout(page, w, h);
    vqe_display_refresh(disp);
    vqe_tick(400);
    vqe_display_refresh(disp);
    save(path, fb, w, h);
    printf("  %s\n", path);
}

int main(void)
{
    printf("qeaf showcase\n");
    qeaf_theme_t light = qeaf_theme_light();
    qeaf_theme_t dark = qeaf_theme_dark();

    render_page("out/qeaf-light.png", &light, 760, 1540);
    render_page("out/qeaf-dark.png", &dark, 760, 1540);
    render_dialog("out/qeaf-dialog.png");
    render_sheet("out/qeaf-sheet.png");
    render_menu("out/qeaf-menu.png");
    return 0;
}
