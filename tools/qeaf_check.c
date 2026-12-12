/**
 * @file qeaf_check.c
 * @brief Behaviour checks for the QEAF component library.
 */

#include "qeaf/qeaf.h"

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

static void noop(void * user) { (void)user; }

static int taps_under;
static void count_under(void * user) { (void)user; taps_under++; }

static void tap_at(vqe_display_t * d, int32_t x, int32_t y)
{
    vqe_input_pointer(d, x, y, true);
    vqe_input_pointer(d, x, y, false);
}

int main(void)
{
    const int W = 420, H = 900;
    uint32_t fb[420 * 900];
    vqe_display_t * disp = vqe_display_create(W, H, fb);

    qeaf_theme_t light = qeaf_theme_light();
    qeaf_theme_use(&light);
    qeaf_animations(false);

    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = W;
    page->style.h = H;
    page->style.bg = light.canvas;
    page->style.bg_opa = 255;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 10);
    vqe_display_set_root(disp, page);

    check(qeaf_theme()->dark == false, "light theme is active");
    check(qeaf_font(15) != NULL, "theme font loads");

    /* 1 button */
    qeaf_button_t btn = qeaf_button(page, "Save", QEAF_VARIANT_PRIMARY,
                                    QEAF_SIZE_MD);
    check(btn.base.root != NULL, "button root");
    check(btn.label != NULL && strcmp(btn.label->text, "Save") == 0,
          "button label");
    check(btn.base.look.bg_opa == 255, "button has solid fill");
    qeaf_button_on_tap(&btn, noop, NULL);

    /* 2 icon button */
    qeaf_icon_button_t icon = qeaf_icon_button(page, "+",
                                               QEAF_VARIANT_SECONDARY,
                                               QEAF_SIZE_SM);
    check(icon.base.root != NULL, "icon button root");
    check(icon.base.root->style.w == icon.base.root->style.h,
          "icon button is square");

    /* 3 card */
    qeaf_card_t card = qeaf_card(page, "Card");
    check(card.base.root != NULL && card.body != NULL, "card root and body");
    check(card.title && strcmp(card.title->text, "Card") == 0,
          "card title");

    /* 4 panel */
    qeaf_panel_t panel = qeaf_panel(page, "PANEL");
    check(panel.base.root != NULL && panel.body != NULL,
          "panel root and body");
    check(panel.base.root->style.bg_opa == 255, "panel has fill");

    /* 5 dialog */
    qeaf_dialog_t dlg = qeaf_dialog(page, "Sure?", "This cannot be undone.");
    check(dlg.scrim != NULL && dlg.card != NULL, "dialog scrim and card");
    check(dlg.scrim->flags & VQE_FLAG_ABS, "dialog scrim is absolute");
    check(dlg.card->style.w_pct == 84, "dialog card has flexible width");
    qeaf_dialog_action(&dlg, "Cancel", QEAF_VARIANT_SECONDARY, noop, NULL);
    check(dlg.actions && dlg.actions->first != NULL, "dialog action button");
    vqe_node_t * dlg_scrim = dlg.scrim;
    qeaf_dialog_close(&dlg);
    check(dlg.scrim == NULL && dlg.base.root == NULL, "dialog closes");
    check(page->last != dlg_scrim, "dialog node is removed");

    /* 6 bottom sheet */
    qeaf_bottom_sheet_t sheet = qeaf_bottom_sheet(page, "Options");
    check(sheet.sheet != NULL && sheet.body != NULL, "sheet root and body");
    check(sheet.sheet->style.h_pct == 55, "sheet height follows the page");
    check(sheet.sheet->flags & VQE_FLAG_SCROLL, "sheet can scroll");
    qeaf_bottom_sheet_close(&sheet);
    check(sheet.scrim == NULL, "sheet closes");

    /* 7 navigation bar */
    qeaf_navigation_bar_t nav = qeaf_navigation_bar(page, "Home", "<");
    check(nav.bar->style.h == 56, "nav bar height");
    qeaf_navigation_bar_set_title(&nav, "Library");
    check(strcmp(nav.title->text, "Library") == 0, "nav title updates");
    qeaf_navigation_bar_action(&nav, "?", noop, NULL);
    check(nav.actions->first != NULL, "nav action added");
    qeaf_navigation_bar_on_back(&nav, noop, NULL);

    /* 8 status bar */
    qeaf_status_bar_t stat = qeaf_status_bar(page, "9:41", "5G");
    check(stat.bar->style.h == 26, "status bar height");
    qeaf_status_bar_set(&stat, "10:02", "LTE");
    check(strcmp(stat.clock->text, "10:02") == 0, "clock updates");

    /* 9 slider */
    qeaf_slider_t slider = qeaf_slider(page, "CPU", 0, 100, 72);
    check(slider.slider != NULL, "slider root");
    check(strcmp(slider.value->text, "72") == 0, "slider readout");
    qeaf_slider_set(&slider, 40);
    check(qeaf_slider_value(&slider) == 40, "slider value set");
    check(strcmp(slider.value->text, "40") == 0, "slider readout follows");
    qeaf_slider_set(&slider, 140);
    check(qeaf_slider_value(&slider) == 100, "slider clamps");

    /* 10 switch */
    qeaf_switch_t sw = qeaf_switch(page, "Auto", true);
    check(qeaf_switch_is_on(&sw), "switch starts on");
    qeaf_switch_set(&sw, false);
    check(!qeaf_switch_is_on(&sw), "switch turns off");

    /* 11 checkbox */
    qeaf_checkbox_t cb = qeaf_checkbox(page, "Agree", false);
    check(!qeaf_checkbox_is_on(&cb), "checkbox starts off");
    qeaf_checkbox_set(&cb, true);
    check(qeaf_checkbox_is_on(&cb), "checkbox turns on");

    /* 12 progress */
    qeaf_progress_t prog = qeaf_progress(page, "Disk", 0, 100, 64,
                                         QEAF_TONE_CAUTION);
    check(strcmp(prog.value->text, "64%") == 0, "progress readout");
    qeaf_progress_set(&prog, 50);
    check(strcmp(prog.value->text, "50%") == 0, "progress updates");

    /* 13 notification */
    qeaf_notification_t note = qeaf_notification(page, "Saved",
        "Your changes are live.", QEAF_TONE_POSITIVE);
    check(note.base.root != NULL && note.title != NULL, "notification root");
    qeaf_notification_set(&note, "Moved", "Now in archive.");
    check(strcmp(note.title->text, "Moved") == 0, "notification updates");
    qeaf_notification_dismiss(&note);
    check(note.base.root == NULL, "notification dismisses");

    /* 14 widget */
    qeaf_widget_t widget = qeaf_widget(page, "Requests", "48.2k", "+12%");
    check(widget.metric && strcmp(widget.metric->text, "48.2k") == 0,
          "widget metric");
    qeaf_widget_set(&widget, "51.0k", "+6%");
    check(strcmp(widget.metric->text, "51.0k") == 0, "widget updates");

    /* 15 app icon */
    qeaf_app_icon_t app = qeaf_app_icon(page, "F", "Files",
                                        QEAF_TONE_ACCENT, QEAF_SIZE_SM);
    check(app.tile->style.w == 46 && app.tile->style.h == 46,
          "small app icon tile");
    qeaf_app_icon_on_tap(&app, noop, NULL);

    /* 16 search bar */
    qeaf_search_bar_t search = qeaf_search_bar(page, "Search");
    check(search.field != NULL && search.go != NULL, "search field and action");
    vqe_node_set_text(search.field, "hello");
    check(strcmp(qeaf_search_text(&search), "hello") == 0, "search text");
    qeaf_search_clear(&search);
    check(strcmp(qeaf_search_text(&search), "") == 0, "search clears");
    qeaf_search_on_submit(&search, noop, NULL);

    /* 17 list item */
    qeaf_list_item_t item = qeaf_list_item(page, "AK", "Ada Kim",
                                           "Design", "Owner");
    check(item.base.root != NULL, "list item root");
    check(item.trail && strcmp(item.trail->text, "Owner") == 0,
          "list item trail");
    qeaf_list_item_on_tap(&item, noop, NULL);

    /* 18 context menu */
    qeaf_context_menu_t menu = qeaf_context_menu(page, 20, 30);
    check(menu.menu != NULL && menu.menu->style.w == 220,
          "context menu root");
    qeaf_context_item(&menu, "Rename", QEAF_TONE_NEUTRAL, noop, NULL);
    qeaf_context_item(&menu, "Delete", QEAF_TONE_NEGATIVE, noop, NULL);
    check(menu.next_index == 2, "context items count");
    qeaf_context_menu_close(&menu);
    check(menu.scrim == NULL, "context menu closes");

    /* States on one button. */
    qeaf_set_state(&btn.base, QEAF_STATE_ACTIVE);
    check((btn.base.main->flags & VQE_FLAG_CHECKED) != 0, "active state");
    check(btn.base.main->style_checked.bg_opa == 255,
          "active state has a look");

    qeaf_set_state(&btn.base, QEAF_STATE_FOCUSED);
    check((btn.base.main->flags & VQE_FLAG_FOCUS) != 0, "focused state");

    qeaf_set_state(&btn.base, QEAF_STATE_PRESSED);
    check((btn.base.main->flags & VQE_FLAG_PRESSED) != 0, "pressed state");
    check(btn.base.main->style_pressed.bg_opa == 255,
          "pressed state has a look");

    qeaf_set_state(&btn.base, QEAF_STATE_DISABLED);
    check((btn.base.main->flags & VQE_FLAG_CLICKABLE) == 0,
          "disabled state drops taps");
    check(btn.base.main->style.opa == 110, "disabled state dims");

    qeaf_set_state(&btn.base, QEAF_STATE_NORMAL);
    check((btn.base.main->flags & VQE_FLAG_CLICKABLE) != 0,
          "normal state restores taps");
    check(qeaf_state(&btn.base) == QEAF_STATE_NORMAL, "state getter");

    /* Flexible size. */
    qeaf_set_width(&btn.base, 200);
    check(btn.base.root->style.w == 200, "width in px");
    qeaf_set_width(&btn.base, 0);
    check(btn.base.root->style.w_pct == 100, "width fills parent");
    qeaf_set_height(&btn.base, 60);
    check(btn.base.root->style.h == 60, "height override");
    qeaf_set_grow(&btn.base, true);
    check(btn.base.root->style.grow, "grow flag");

    /* All 18 components expose distinct roots. */
    vqe_node_t * roots[] = {
        btn.base.root, icon.base.root, card.base.root, panel.base.root,
        nav.base.root, stat.base.root, slider.base.root, sw.base.root,
        cb.base.root, prog.base.root, widget.base.root, app.base.root,
        search.base.root, item.base.root
    };
    bool distinct = true;
    for(size_t i = 0; i < sizeof(roots) / sizeof(roots[0]); i++)
        for(size_t j = i + 1; j < sizeof(roots) / sizeof(roots[0]); j++)
            if(roots[i] == roots[j]) distinct = false;
    check(distinct, "component roots are distinct");

    /* Overlay scrims must eat taps aimed at the page below. */
    vqe_node_t * hit_page = vqe_node_new(NULL);
    hit_page->style.w = 400;
    hit_page->style.h = 400;
    hit_page->style.bg = light.canvas;
    hit_page->style.bg_opa = 255;
    vqe_node_set_flow(hit_page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 10);
    vqe_display_set_root(disp, hit_page);

    qeaf_button_t under = qeaf_button(hit_page, "Under",
                                      QEAF_VARIANT_PRIMARY, QEAF_SIZE_MD);
    qeaf_button_on_tap(&under, count_under, NULL);
    vqe_layout(hit_page, 400, 400);

    int32_t hx = under.base.root->x + 12;
    int32_t hy = under.base.root->y + 12;

    qeaf_dialog_t block_dlg = qeaf_dialog(hit_page, "Block", "Body");
    vqe_layout(hit_page, 400, 400);
    tap_at(disp, hx, hy);
    check(taps_under == 0, "dialog scrim blocks the page");
    qeaf_dialog_close(&block_dlg);

    qeaf_bottom_sheet_t block_sheet = qeaf_bottom_sheet(hit_page, "Block");
    vqe_layout(hit_page, 400, 400);
    tap_at(disp, hx, hy);
    check(taps_under == 0, "sheet scrim blocks the page");
    qeaf_bottom_sheet_close(&block_sheet);

    qeaf_context_menu_t block_menu = qeaf_context_menu(hit_page, 260, 260);
    qeaf_context_item(&block_menu, "Item", QEAF_TONE_NEUTRAL, noop, NULL);
    vqe_layout(hit_page, 400, 400);
    vqe_node_t * menu_scrim = block_menu.scrim;
    tap_at(disp, hx, hy);
    check(taps_under == 0, "menu scrim blocks the page");
    check(hit_page->last != menu_scrim, "menu scrim closes on tap");

    /* The notification close glyph removes the banner. */
    qeaf_notification_t closeable = qeaf_notification(hit_page, "Saved",
        "Tap x to close.", QEAF_TONE_POSITIVE);
    vqe_layout(hit_page, 400, 400);
    vqe_node_t * note_root = closeable.base.root;
    int32_t nx = closeable.close->x + closeable.close->w / 2;
    int32_t ny = closeable.close->y + closeable.close->h / 2;
    tap_at(disp, nx, ny);
    check(hit_page->last != note_root, "notification x closes the banner");

    /* Vector path: parse, layout, fill, and reject bad input. */
    vqe_path_t * square = vqe_path_new();
    check(vqe_path_parse(square, "M0 0 L100 0 L100 100 L0 100 Z"),
          "path parser accepts a square");
    check(!vqe_path_parse(square, "X 1 2"), "path parser rejects bad input");
    vqe_path_parse(square, "M0 0 L100 0 L100 100 L0 100 Z");

    vqe_node_t * path_page = vqe_node_new(NULL);
    path_page->style.w = 200;
    path_page->style.h = 200;
    path_page->style.bg = light.canvas;
    path_page->style.bg_opa = 255;
    vqe_display_set_root(disp, path_page);

    vqe_node_t * pn = vqe_path_node(path_page, square, 100, 100,
                                    light.positive);
    pn->style.w = pn->style.h = 80;
    vqe_layout(path_page, 200, 200);
    vqe_display_refresh(disp);

    uint32_t inside = fb[40 * W + 40];
    uint32_t outside = fb[150 * W + 150];
    check(inside == 0x1F9D63, "path fills its inside");
    check(outside == 0xF4F5F9, "path leaves the outside clear");

    /* Dark theme. */
    qeaf_theme_t dark = qeaf_theme_dark();
    qeaf_theme_use(&dark);
    check(qeaf_theme()->dark, "dark theme is active");
    check(qeaf_theme()->canvas.r != light.canvas.r, "dark theme repaints");

    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
