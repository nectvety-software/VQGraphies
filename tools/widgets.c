/**
 * @file widgets.c
 * @brief Widget and component checks on the VQE engine, across all skins.
 *
 * The checks read the laid-out node styles directly: the engine node is an
 * open struct, so the test can assert what a painter did without a getter for
 * every field.
 */

#include "vqg/vqg.h"
#include "vqg/vqg_node.h"
#include "vqg/vqg_paint.h"
#include "vqg/vqg_skin.h"
#include "vqg/vqg_view.h"
#include "vqg/vqg_kit.h"

#include "vqe.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define W 360
#define H 640

static int checks;
static int failures;
static const char * current;

static void check(bool ok, const char * what)
{
    checks++;
    if(!ok) {
        failures++;
        printf("  FAIL [%s] %s\n", current, what);
    }
}

static bool same(vqg_color_t a, vqg_color_t b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static void run_skin(const vqg_skin_t * skin, vqe_display_t * disp)
{
    current = skin->name;
    vqg_skin_wear_skin(skin);

    bool dark = !skin->light;
    bool squared = skin->shape.squared;

    vqg_sheet_t * sheet = vqg_sheet_new();
    vqg_sheet_present(sheet);
    vqe_display_set_root(disp, sheet);
    vqg_node_pad(sheet, 16);
    vqg_node_column(sheet, 8);

    /* ---- Action ---- */
    vqg_node_t * solid = vqg_node_action(sheet, "Deploy", VQG_ACTION_SOLID,
                                         VQG_TONE_ACCENT);
    check(solid != NULL, "solid action exists");
    check(same(solid->style.bg, vqg_color_of(VQG_ROLE_ACCENT)),
          "solid action uses the accent fill");
    check(same(solid->style.text, vqg_color_of(VQG_ROLE_ON_ACCENT)),
          "solid action uses on-accent ink");
    /* A pill-action skin (Material 3) uses the pill radius instead. Assert
     * against what the skin actually declares, so the check still has teeth:
     * a wrong radius fails in every skin. */
    vqg_metric_t want_role = skin->shape.pill_actions ? VQG_RADIUS_PILL
                                                      : VQG_RADIUS_MD;
    check(solid->style.radius == (squared ? 0 : vqg_radius(want_role)),
          "solid action radius follows the skin");

    vqg_node_t * outline = vqg_node_action(sheet, "Rollback",
                                           VQG_ACTION_OUTLINE, VQG_TONE_NEUTRAL);
    check(outline->style.bg_opa == 0, "outline action is transparent");
    check(outline->style.border_w > 0, "outline action has a border");

    vqg_node_t * ghost = vqg_node_action(sheet, "Docs", VQG_ACTION_GHOST,
                                         VQG_TONE_NEUTRAL);
    check(ghost->style.bg_opa == 0 && ghost->style.border_w == 0,
          "ghost action draws no chrome");

    /* ---- Chip ---- */
    vqg_node_t * chip = vqg_node_chip(sheet, "LIVE", VQG_TONE_POSITIVE);
    vqg_color_t chip_fill, chip_ink;
    vqg_tone_pair(VQG_TONE_POSITIVE, &chip_fill, &chip_ink);
    check(same(chip->style.bg, chip_fill), "chip uses the tone fill");
    check(same(chip->style.text, chip_ink), "chip uses the tone ink");
    check(chip->style.radius == (squared ? 0 : VQG_RADIUS_PILL),
          "chip uses the pill radius");

    /* ---- Meter ---- */
    vqg_meter_view_t meter = vqg_meter_new(sheet, "DISK", 0, 100, 64,
                                           VQG_TONE_CAUTION);
    check(meter.bar && meter.bar->kind == VQE_NODE_BAR, "meter owns a bar");
    check(vqg_meter_value(&meter) == 64, "meter keeps its value");
    vqg_meter_set(&meter, 120, NULL);
    check(vqg_meter_value(&meter) == 100, "meter clamps to its range");

    /* ---- Slider ---- */
    vqg_slide_view_t slide = vqg_slide_new(sheet, "CPU", 0, 100, 72);
    check(slide.slider && slide.slider->kind == VQE_NODE_SLIDER,
          "slide owns a slider");
    check(vqg_slide_value(&slide) == 72, "slide keeps its value");
    vqg_slide_set(&slide, 40);
    check(vqg_slide_value(&slide) == 40, "slide sets its value");

    /* ---- Switch + check ---- */
    vqg_toggle_view_t toggle = vqg_toggle_new(sheet, "Alarms", NULL, true);
    check(vqg_toggle_is_on(&toggle), "toggle starts on");
    vqg_toggle_set(&toggle, false);
    check(!vqg_toggle_is_on(&toggle), "toggle sets off");

    vqg_check_view_t box = vqg_check_new(sheet, "Accept", false);
    check(!vqg_check_is_on(&box), "check starts off");
    vqg_check_set(&box, true);
    check(vqg_check_is_on(&box), "check sets on");
    check(strcmp(vqg_check_label(&box), "Accept") == 0, "check keeps its text");

    /* ---- Field ---- */
    vqg_textbox_view_t box_in = vqg_textbox_new(sheet, "NAME", "type here",
                                                NULL, NULL, false);
    vqg_textbox_set_text(&box_in, "edge");
    check(strcmp(vqg_textbox_text(&box_in), "edge") == 0, "text box stores text");
    check(box_in.field && box_in.field->kind == VQE_NODE_TEXTAREA,
          "text box owns a field");
    check(vqg_textbox_text(&box_in)[0] != 0, "text box reads back");

    vqg_textbox_set_invalid(&box_in, true);
    vqg_node_t * shell = box_in.field ? box_in.field->parent : NULL;
    check(shell && same(shell->style.border, vqg_color_of(VQG_ROLE_NEGATIVE)),
          "invalid field turns its edge negative");

    /* A field's corner is tied to whether the skin pairs it with a pill
     * action: those systems draw a 4 dp field beside a round button, and the
     * contrast is the point. Every other skin keeps the medium radius it was
     * designed around. Asserting this both ways means neither value can drift
     * unnoticed — the unconditional-small version of this rule reshaped every
     * field in six skins and no gate noticed. */
    if(shell) {
        vqg_metric_t want_field = skin->shape.pill_actions ? VQG_RADIUS_SM
                                                          : VQG_RADIUS_MD;
        check(shell->style.radius == (squared ? 0 : vqg_radius(want_field)),
              "field radius follows the skin");
    }

    /* ---- Picker ---- */
    vqg_picker_view_t pick = vqg_picker_new(sheet, "REGION",
                                            "eu-west-1\nus-east-1\nap-south-1");
    vqg_picker_choose(&pick, 1);
    char buf[32];
    vqg_picker_text(&pick, buf, sizeof(buf));
    check(strcmp(buf, "us-east-1") == 0, "picker selects an option");
    check(vqg_picker_index(&pick) == 1, "picker keeps its index");

    /* A picker opens a popup list; a row selects an option. */
    vqe_layout(sheet, W, H);
    int32_t px = pick.root->x + pick.root->w / 2;
    int32_t py = pick.root->y + pick.root->h / 2;
    vqe_input_pointer(disp, px, py, true);
    vqe_input_pointer(disp, px, py, false);
    vqe_layout(sheet, W, H);

    vqe_node_t * popup = sheet->last;
    int32_t row_h = (popup->h - 8) / 3;
    int32_t row_x = popup->x + 12;
    int32_t row_y = popup->y + 4 + 2 * row_h + row_h / 2;
    vqe_input_pointer(disp, row_x, row_y, true);
    vqe_input_pointer(disp, row_x, row_y, false);
    check(vqg_picker_index(&pick) == 2, "popup row selects an option");
    vqg_picker_text(&pick, buf, sizeof(buf));
    check(strcmp(buf, "ap-south-1") == 0,
          "popup selection updates the label");

    /* ---- Multiline field ---- */
    vqg_textbox_view_t notes = vqg_textbox_new(sheet, "NOTES", "add notes",
                                               NULL, NULL, true);
    check(notes.field && (notes.field->flags & VQE_FLAG_MULTILINE),
          "multiline field carries the wrap flag");
    vqg_textbox_set_text(&notes, "one\ntwo");
    check(strchr(vqg_textbox_text(&notes), '\n') != NULL,
          "multiline field keeps newlines");

    vqe_layout(sheet, W, H);
    int32_t nx = notes.field->x + 4;
    int32_t ny = notes.field->y + 4;
    vqe_input_pointer(disp, nx, ny, true);
    vqe_input_pointer(disp, nx, ny, false);
    vqe_input_key(disp, '!');
    check(strcmp(vqg_textbox_text(&notes), "one\ntwo!") == 0,
          "typing appends at the caret");
    vqe_input_cursor(disp, -3);
    vqe_input_key(disp, 'X');
    check(strcmp(vqg_textbox_text(&notes), "one\ntXwo!") == 0,
          "typing inserts at the caret");
    vqe_input_backspace(disp);
    vqe_input_cursor(disp, 99);
    vqe_input_key(disp, '\n');
    check(strcmp(vqg_textbox_text(&notes), "one\ntwo!\n") == 0,
          "Enter adds a line in a multiline field");
    vqe_input_blur(disp);

    /* ---- Card + list ---- */
    vqg_card_view_t card = vqg_card_new(sheet, "Fleet", "LIVE",
                                        VQG_TONE_POSITIVE);

    /* A card is opaque — unless the skin is a glass one, where the whole point
     * is that the pane is not. The invariant still has teeth: a glass card must
     * carry a frost, or it would simply be a translucent box over the backdrop,
     * which is the washed-out look the frost exists to avoid. */
    if(skin->shape.glass > 0) {
        check(card.root && card.root->style.frost > 0,
              "glass card is frosted rather than merely translucent");
        check(card.root->style.bg_opa < 255, "glass card lets the backdrop through");
    }
    else {
        check(card.root && card.root->style.bg_opa == 255, "card is opaque");
    }
    check(card.trail != NULL, "card has a header chip");

    vqg_list_view_t list = vqg_list_new(sheet, "Nodes", "No nodes");
    check(list.empty != NULL, "empty list shows a placeholder");
    vqg_row_view_t row = vqg_list_add(&list, "01", "edge", "eu", "OK",
                                      VQG_TONE_POSITIVE);
    check(list.empty == NULL, "adding a row drops the placeholder");
    check(row.root && row.tail != NULL, "row has a tail chip");
    vqg_row_mark(&row, true);
    check(row.root->style.bg_opa == 255 && row.root->style.border_side
                                             == VQE_SIDE_LEFT,
          "marked row gets a wash and a leading bar");
    vqg_row_set_tail(&row, "DOWN", VQG_TONE_NEGATIVE);
    check(row.tail != NULL, "row tail updates");
    vqg_list_clear(&list);
    check(list.count == 0, "list clears");

    /* ---- Dialog, avatar, gauge, trend ---- */
    vqg_dialog_view_t dialog = vqg_dialog_new(sheet, "Sure?", "This resets.");
    vqg_node_t * d_btn = vqg_dialog_action(&dialog, "OK", VQG_ACTION_SOLID,
                                           VQG_TONE_NEGATIVE);
    check(d_btn != NULL, "dialog adds an action");

    vqg_avatar_view_t avatar = vqg_avatar_new(sheet, "AK", 40, VQG_TONE_ACCENT);
    check(avatar.initials && strcmp(avatar.initials->text, "AK") == 0,
          "avatar keeps its initials");
    check(avatar.root->style.bg_opa == 255, "avatar has a tinted disc");

    vqg_gauge_kit_t gauge = vqg_kit_gauge(sheet, 120, "days");
    vqg_kit_gauge_set(&gauge, 87, NULL);
    check(gauge.arc && gauge.arc->value == 87, "gauge keeps its reading");
    check(gauge.reading && strcmp(gauge.reading->text, "87%") == 0,
          "gauge formats the reading");

    vqg_trend_kit_t trend = vqg_kit_trend(sheet, 8, 0, 100, VQG_TONE_ACCENT);
    int32_t data[8] = { 10, 20, 30, 40, 50, 60, 70, 80 };
    vqg_kit_trend_fill(&trend, data, 8);
    check(trend.chart->point_count == 8, "trend keeps every point");

    /* ---- Layout ---- */
    vqe_layout(sheet, W, H);
    check(sheet->w == W && sheet->h == H, "sheet fills the display");
    check(solid->w > 20 && solid->h >= 44, "action has a tappable size");
    check(chip->w > 20 && chip->h > 10, "chip has content size");

    /* ---- Input: slider drag + switch toggle ---- */
    int32_t sy = slide.slider->y + slide.slider->h / 2;
    int32_t sx = slide.slider->x + slide.slider->w / 2;
    vqe_input_pointer(disp, sx, sy, true);
    vqe_input_pointer(disp, sx, sy, false);
    check(vqg_slide_value(&slide) >= 45 && vqg_slide_value(&slide) <= 55,
          "slider follows a centre press");

    bool before = vqg_toggle_is_on(&toggle);
    int32_t tx = toggle.sw->x + toggle.sw->w / 2;
    int32_t ty = toggle.sw->y + toggle.sw->h / 2;
    vqe_input_pointer(disp, tx, ty, true);
    vqe_input_pointer(disp, tx, ty, false);
    check(vqg_toggle_is_on(&toggle) != before, "switch toggles on press");

    /* ---- Keyboard focus + animation ---- */
    vqe_input_focus_next(disp);
    check(vqg_sheet_current() != NULL && solid->flags & VQE_FLAG_FOCUS,
          "Tab focuses the first action");
    vqe_input_focus_next(disp);
    check(!(solid->flags & VQE_FLAG_FOCUS), "Tab moves the focus on");

    vqe_anim_fade(solid, 0, 100);
    vqe_tick(50);
    check(solid->style.opa > 0 && solid->style.opa < 255,
          "fade passes through a middle value");
    vqe_tick(60);
    check(solid->style.opa == 0, "fade reaches its target");
    vqe_anim_fade(solid, 255, 0);

    if(!skin->shape.flat) {
        check(dialog.root->style.gradient, "floating dialogs get a gradient");
    }

    /* ---- Long popup: capped height + drag scroll ---- */
    vqg_sheet_t * probe = vqg_sheet_new();
    vqe_display_set_root(disp, probe);
    vqg_node_pad(probe, 16);
    vqg_node_column(probe, 8);
    vqg_picker_view_t longp = vqg_picker_new(probe, "ZONE",
        "a1\na2\na3\na4\na5\na6\na7\na8\na9\na10\na11\na12\na13\na14\na15"
        "\na16\na17\na18\na19\na20\na21\na22\na23\na24\na25"
        "\na26\na27\na28\na29\na30\na31\na32\na33\na34\na35"
        "\na36\na37\na38\na39\na40");
    vqe_layout(probe, W, H);
    vqe_input_pointer(disp, longp.field->x + 20, longp.field->y + 10, true);
    vqe_input_pointer(disp, longp.field->x + 20, longp.field->y + 10, false);
    vqe_layout(probe, W, H);

    vqg_node_t * lp_popup = probe->last;
    check(lp_popup->flags & VQE_FLAG_SCROLL, "long popup scrolls");
    check(lp_popup->y >= 0 && lp_popup->y + lp_popup->h <= H,
          "long popup fits the screen");
    check(lp_popup->h < lp_popup->content_h + 8, "long popup is capped");

    int32_t dx = lp_popup->x + 20;
    int32_t dy = lp_popup->y + 20;
    vqe_input_pointer(disp, dx, dy, true);
    vqe_input_move(disp, dx, dy - 60);
    vqe_input_pointer(disp, dx, dy - 60, false);
    check(lp_popup->scroll_y > 0, "drag scrolls the popup");

    /* The drag is a feel, not a jump: the content must have moved by the
     * distance the finger did, not by some eased fraction of it. */
    check(lp_popup->scroll_y == 60, "popup drag tracks the finger 1:1");

    /* Pulling past the top resists, then springs back to zero. */
    lp_popup->scroll_y = 0;
    vqe_input_pointer(disp, dx, lp_popup->y + 6, true);
    for(int32_t y = lp_popup->y + 18; y < lp_popup->y + 120; y += 12) {
        vqe_input_move(disp, dx, y);
        vqe_tick(16);
    }
    bool gave = lp_popup->scroll_y < 0;
    vqe_input_pointer(disp, dx, lp_popup->y + 120, false);
    for(int i = 0; i < 90; i++) vqe_tick(16);

    check(gave, "the popup's top gives when pulled");
    check(lp_popup->scroll_y == 0, "the popup springs back to the top");
    check(vqe_scroll_velocity(lp_popup) == 0.0f, "the popup settles to rest");

    /* vqg_node_elastic exposes the same knobs through the vocabulary. */
    vqg_node_elastic(probe, 0, 255);
    check(probe->style.overscroll == 0, "elastic(0) asks for a hard stop");
    check(probe->style.overscroll_resist == 255,
          "elastic resist is stored as given");

    vqg_sheet_dismiss(probe);
    vqe_display_set_root(disp, sheet);
    vqe_layout(sheet, W, H);

    /* ---- Re-skin replay ---- */
    vqg_color_t old_bg = solid->style.bg;
    const vqg_skin_t * other = dark ? vqg_skin_preset_aurora()
                                    : vqg_skin_preset_ember();
    vqg_skin_wear_skin(other);
    check(!same(solid->style.bg, old_bg), "re-skin repaints a solid action");
    check(same(solid->style.bg, vqg_color_of(VQG_ROLE_ACCENT)),
          "repainted action uses the new accent");

    /* Back to the skin under test for the next block. */
    vqg_skin_wear_skin(skin);

    vqg_sheet_dismiss(sheet);
}

int main(void)
{
    uint32_t * fb = (uint32_t *)calloc((size_t)W * H, 4);
    if(!fb) return 1;
    vqe_display_t * disp = vqe_display_create(W, H, fb);
    if(!disp) return 1;

    uint32_t n = vqg_skin_preset_count();
    for(uint32_t i = 0; i < n; i++) run_skin(vqg_skin_preset_at(i), disp);

    printf("%d checks, %d failures across %u skins\n",
           checks, failures, (unsigned)n);

    vqe_display_free(disp);
    free(fb);
    vqe_font_close_all();
    return failures == 0 ? 0 : 1;
}
