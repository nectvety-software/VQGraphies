/**
 * @file fileapp.c
 * @brief The reference application screen: a file manager.
 *
 * This is not a test. It exists because a component library is only proven by
 * a real screen, and a design language is only proven by a screen that uses
 * more than one component. Everything here is built from the public API —
 * no private painter, no hard-coded colour, no skin name.
 *
 * The frame is 390 x 844, which is the logical size of a modern phone and the
 * frame size a designer would set up in Figma. It is rendered 1:1, so the PNG
 * *is* the frame: measure anything on it and the number is the dp value.
 *
 * Vertical budget, which is the whole design constraint:
 *
 *     status    24
 *     top bar   64
 *     body     676   <- scrolls; 5 rows fit without scrolling at rest
 *     nav       80
 *     ------------
 *     total    844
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
#include "backdrop.h"

/*============================================================================
 * FRAME
 *===========================================================================*/

#define FW 390
#define FH 844

static vqe_display_t * s_disp;
static uint32_t      * s_fb;

/**
 * Wallpaper, for the glass skin only.
 *
 * Every other skin paints its own canvas and returns false here, so the screen
 * stays flat and the file rows remain the subject. Glass is the exception: a
 * frosted pane samples what is behind it, and over a flat canvas the ink that
 * the skin chose for a bright backdrop lands on near-black and disappears.
 */
static bool paint_backdrop(void * user, vqe_canvas_t * canvas)
{
    (void)user;

    const vqg_skin_t * skin = vqg_skin_current();
    if(!skin || skin->shape.glass <= 0) return false;

    vqg_backdrop_draw(canvas, FW, FH);
    return true;
}

static void display_setup(void)
{
    s_fb = (uint32_t *)calloc((size_t)FW * FH, 4);
    if(!s_fb) { fprintf(stderr, "oom\n"); exit(1); }

    s_disp = vqe_display_create(FW, FH, s_fb);
    if(!s_disp) { fprintf(stderr, "display\n"); exit(1); }

    vqe_display_set_backdrop(s_disp, paint_backdrop, NULL);
}

static bool export_png(const char * path)
{
    vqe_display_refresh(s_disp);

    uint8_t * rgb = (uint8_t *)malloc((size_t)FW * FH * 3);
    if(!rgb) return false;

    for(size_t i = 0; i < (size_t)FW * FH; i++) {
        uint32_t px = s_fb[i];
        rgb[i * 3 + 0] = (uint8_t)((px >> 16) & 0xFF);
        rgb[i * 3 + 1] = (uint8_t)((px >> 8) & 0xFF);
        rgb[i * 3 + 2] = (uint8_t)(px & 0xFF);
    }

    bool ok = png_write_rgb(path, rgb, FW, FH);
    free(rgb);
    return ok;
}

/*============================================================================
 * SCREEN
 *===========================================================================*/

static void on_tap(vqg_node_t * node, void * user) { (void)node; (void)user; }

/**
 * A section heading with an optional trailing action.
 *
 * Kept local rather than promoted to the kit layer: it is three lines, and a
 * kit is only worth its name when it owns a shape the caller would otherwise
 * get wrong.
 */
static vqg_node_t * section(vqg_node_t * parent, const char * title,
                            const char * action)
{
    vqg_node_t * row = vqg_node_new(parent);
    vqg_node_width(row, VQG_PCT(100));
    vqg_node_height(row, VQG_FIT_CONTENT);
    vqg_node_flow(row, VQG_FLOW_ROW, VQG_ALIGN_BETWEEN, VQG_ALIGN_CENTER, 8);

    vqg_node_t * label = vqg_node_text(row, title, VQG_TYPE_LABEL);
    vqg_paint_text_as(label, VQG_TYPE_LABEL, VQG_ROLE_INK_SOFT);

    if(action && action[0]) {
        vqg_node_t * link = vqg_node_text(row, action, VQG_TYPE_LABEL);
        vqg_paint_text_on(link, VQG_TYPE_LABEL, VQG_TONE_ACCENT);
    }

    return row;
}

/**
 * Storage summary card.
 *
 * The meter is the only place on this screen where a quantity is shown as a
 * length rather than a number, which is why it earns a card of its own: the
 * number is the fact, the bar is the feeling that it is filling up.
 *
 * The percentage appears exactly once. An earlier version had a "66%" chip in
 * the header *and* the meter's own readout, which is the same fact printed
 * twice — a reader spends a beat checking whether they disagree.
 */
static void build_storage(vqg_node_t * parent)
{
    vqg_card_view_t card = vqg_card_new(parent, NULL, NULL, VQG_TONE_NEUTRAL);

    /* The card's default horizontal padding is the roomier gap, which is right
     * for a card that stands alone. Here it sits directly above a file group
     * whose rows pad at `frame/pad-card`, and 24 vs 16 leaves the two cards'
     * content 8 dp out of line — the kind of misalignment that reads as sloppy
     * without anyone being able to say why. Both cards use 16. */
    vqg_node_pad_hor(card.body, vqg_metric(VQG_PAD_CARD));

    vqg_node_t * head = vqg_node_new(card.body);
    vqg_node_width(head, VQG_PCT(100));
    vqg_node_height(head, VQG_FIT_CONTENT);
    vqg_node_flow(head, VQG_FLOW_ROW, VQG_ALIGN_BETWEEN, VQG_ALIGN_CENTER, 8);

    vqg_node_t * title = vqg_node_text(head, "Storage", VQG_TYPE_LABEL);
    vqg_paint_text_as(title, VQG_TYPE_LABEL, VQG_ROLE_INK);

    /* "Manage" is a text link, not a ghost button, and that is a layout
     * decision as much as a visual one: a button carries a 44 px minimum
     * height, which would make this header row 44 tall for one word and push
     * the file list down by 28 — enough to put the last row under the compose
     * button. A link also matches "See all" in the section header, so the two
     * "go deeper" affordances read as the same kind of thing. */
    vqg_node_t * manage = vqg_node_text(head, "Manage", VQG_TYPE_LABEL);
    vqg_paint_text_on(manage, VQG_TYPE_LABEL, VQG_TONE_ACCENT);

    /* The caption is the used-of-total line and the readout is the percentage,
     * so the whole quantity reads as one sentence across the card. */
    vqg_meter_view_t meter = vqg_meter_new(card.body,
                                           "42.6 GB of 64 GB used",
                                           0, 100, 66, VQG_TONE_ACCENT);
    vqg_node_fill_width(meter.bar);
}

/**
 * The whole screen.
 *
 * Order matters and is the design: chrome is a column of three bands, and the
 * body is the only band that grows. Nothing here positions anything by
 * absolute coordinate except the compose button, because a FAB is the one
 * element that is deliberately off the grid.
 */
static vqg_node_t * build_screen(void)
{
    vqg_sheet_t * sheet = vqg_sheet_current();
    vqg_node_column(sheet, 0);

    vqg_kit_status(sheet, "9:41", "100%", 0);

    vqg_topbar_kit_t top = vqg_kit_topbar(sheet, "Files", NULL);
    vqg_kit_topbar_action(&top, "Q", on_tap, NULL);      /* search   */
    vqg_kit_topbar_action(&top, "...", on_tap, NULL);    /* overflow */

    vqg_node_t * body = vqg_node_new(sheet);
    vqg_node_grow(body, true);
    vqg_node_width(body, VQG_PCT(100));
    vqg_node_pad(body, vqg_gap(VQG_GAP_MD));
    vqg_node_pad_hor(body, vqg_metric(VQG_MARGIN));
    vqg_node_column(body, vqg_gap(VQG_GAP_MD));
    vqg_node_scrolls(body, true);
    vqg_node_clips(body, true);

    vqg_textbox_view_t search = vqg_textbox_new(body, NULL, "Search files",
                                                "Q", NULL, false);
    vqg_node_fill_width(search.root);
    /* The field's natural height is 30, which is a fine *look* for a compact
     * search bar and too small a *target* for a thumb. Raising the box to 40
     * fixes both; the engine's hit margin then carries it the rest of the way
     * to the 48 the grid asks for. */
    vqg_node_height(search.root, 40);

    build_storage(body);

    vqg_node_t * segs = vqg_kit_segments(body, 4, vqg_gap(VQG_GAP_XS));
    vqg_kit_segment(segs, "All", true);
    vqg_kit_segment(segs, "Docs", false);
    vqg_kit_segment(segs, "Media", false);
    vqg_kit_segment(segs, "Images", false);

    section(body, "RECENT", "See all");

    vqg_filelist_view_t files = vqg_filelist_new(body);
    vqg_filelist_add(&files, "PDF", "Q4-roadmap.pdf", "2.4 MB · Today",
                     "2.4 MB", VQG_TONE_NEGATIVE);
    vqg_filelist_add(&files, "IMG", "screenshot-1412.png", "812 KB · Today",
                     "812 KB", VQG_TONE_POSITIVE);
    vqg_filelist_add(&files, "DIR", "Design assets", "24 items · Yesterday",
                     NULL, VQG_TONE_ACCENT);
    vqg_filelist_add(&files, "VID", "demo-cut.mp4", "148 MB · 12 Dec",
                     "148 MB", VQG_TONE_INFO);
    vqg_filelist_add(&files, "DOC", "Contract-2026.docx", "96 KB · 11 Dec",
                     "96 KB", VQG_TONE_CAUTION);

    vqg_bottomtab_kit_t nav = vqg_kit_bottomtab(sheet, 4);
    vqg_kit_tab_add(&nav, 0, "=", "Files",  on_tap, NULL);
    vqg_kit_tab_add(&nav, 1, "o", "Recent", on_tap, NULL);
    vqg_kit_tab_add(&nav, 2, "@", "Shared", on_tap, NULL);
    vqg_kit_tab_add(&nav, 3, "*", "Me",     on_tap, NULL);
    vqg_kit_bottomtab_select(&nav, 0);

    /* Compose: the one absolute element on the screen. It sits one gap above
     * the navigation bar, which is the only place on the screen that is
     * allowed to break the flow — a FAB is meant to look detached.
     *
     * Size and radius are set *after* the painter, because vqg_paint_action
     * owns both: it resets w/h to content and the radius to the skin's action
     * radius. Painting first and shaping second is the contract. */
    vqg_node_t * fab = vqg_node_new(sheet);
    vqg_paint_action(fab, VQG_ACTION_SOLID, VQG_TONE_ACCENT);
    vqg_node_size(fab, 56, 56);
    vqg_node_round(fab, VQG_RADIUS_PILL);
    vqg_node_t * plus = vqg_node_text(fab, "+", VQG_TYPE_TITLE);
    vqg_node_center(plus);
    plus->style.text = vqg_color_of(VQG_ROLE_ON_ACCENT);
    vqg_node_on_tap(fab, on_tap, NULL);
    vqg_node_trail(fab, VQG_ALIGN_END, VQG_ALIGN_END,
                   -vqg_metric(VQG_MARGIN),
                   -(vqg_metric(VQG_BAR_BOTTOM) + vqg_gap(VQG_GAP_MD)));

    return body;
}

/*============================================================================
 * MAIN
 *===========================================================================*/

int main(int argc, char ** argv)
{
    const char * outdir = (argc > 1) ? argv[1] : "out";
    const char * only   = (argc > 2) ? argv[2] : NULL;

    display_setup();
    vqg_begin();

    uint32_t n = vqg_skin_preset_count();

    for(uint32_t i = 0; i < n; i++) {
        const vqg_skin_t * skin = vqg_skin_preset_at(i);
        if(only && strcmp(only, skin->name) != 0) continue;

        vqg_sheet_t * sheet = vqg_sheet_new();
        vqg_sheet_present(sheet);
        vqe_display_set_root(s_disp, sheet);
        vqg_skin_wear_skin(skin);

        vqg_node_t * body = build_screen();
        vqe_layout(sheet, FW, FH);

        if(getenv("VQG_DEBUG")) {
            printf("---- %s ----\n", skin->name);
            printf("  screen %dx%d  content_h %d\n", FW, FH, sheet->content_h);
            for(vqg_node_t * c = sheet->first; c; c = c->next)
                printf("  band y=%3d h=%3d  (content %d)\n",
                       c->y, c->h, c->content_h);
            printf("  -- body blocks --\n");
            for(vqg_node_t * c = body->first; c; c = c->next)
                printf("     y=%3d h=%3d bottom=%3d\n", c->y, c->h, c->y + c->h);
        }

        char path[512];
        snprintf(path, sizeof(path), "%s/app-%s.png", outdir, skin->name);
        if(export_png(path)) printf("  %-14s -> %s\n", skin->name, path);
        else fprintf(stderr, "  %-14s FAILED\n", skin->name);

        vqg_sheet_dismiss(sheet);
    }

    vqe_display_free(s_disp);
    free(s_fb);
    vqe_font_close_all();
    return 0;
}
