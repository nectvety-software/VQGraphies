/**
 * @file hello.c
 * @brief Minimal VQGraphies example: one card, one action, one skin switch.
 *
 * This shows the vocabulary rather than the plumbing. For the display setup
 * that a real target needs, see tools/shot.c.
 */

#include "vqg/vqg.h"

void example_build_demo(vqg_node_t * page)
{
    /* Page: a column with generous outer spacing. */
    vqg_node_pad(page, vqg_gap(VQG_GAP_LG));
    vqg_node_column(page, vqg_gap(VQG_GAP_LG));

    /* A raised card. Depth is an intent; the skin decides shadow vs border. */
    vqg_node_t * card = vqg_node_surface(page, VQG_DEPTH_RAISED);
    vqg_node_width(card, VQG_PCT(100));
    vqg_node_column(card, vqg_gap(VQG_GAP_SM));

    /* Text roles, not font sizes. */
    vqg_node_text(card, "NODES ONLINE", VQG_TYPE_CAPTION);

    vqg_node_t * value = vqg_node_text(card, "1,284", VQG_TYPE_DISPLAY);
    vqg_node_fill_width(value);

    /* A chip asks for a tone and gets a legible fill+ink pair. */
    vqg_node_chip(card, "+12.4%", VQG_TONE_POSITIVE);

    /* Actions: variant is the visual weight, tone is the meaning. */
    vqg_node_t * row = vqg_node_new(card);
    vqg_node_width(row, VQG_PCT(100));
    vqg_node_row(row, vqg_gap(VQG_GAP_SM));

    vqg_node_action(row, "Deploy", VQG_ACTION_SOLID, VQG_TONE_ACCENT);
    vqg_node_action(row, "Details", VQG_ACTION_GHOST, VQG_TONE_NEUTRAL);

    /* Wearing another skin repaints this whole tree in place. */
    vqg_skin_wear("ember");
}
