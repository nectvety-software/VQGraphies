/**
 * @file vqe_smoke_qeaf.c
 * @brief Minimal consumer of the org.vqgraphies.qeaf .vqe package.
 *
 * Needs `-Iinclude` and `lib/libqeaf.a lib/libvqe.a -lm`. Builds a dark-theme
 * page with a button and a card, no display needed.
 */

#include "qeaf/qeaf.h"

#include <stdio.h>

#define W 220
#define H 220

int main(void)
{
    qeaf_theme_t theme = qeaf_theme_dark();
    qeaf_theme_use(&theme);
    qeaf_animations(false);

    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = W;
    page->style.h = H;
    page->style.bg = theme.canvas;
    page->style.bg_opa = 255;
    page->style.pad_top = page->style.pad_left = 16;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_STRETCH, 12);

    qeaf_button_t btn = qeaf_button(page, "Save", QEAF_VARIANT_PRIMARY,
                                    QEAF_SIZE_MD);
    qeaf_card_t card = qeaf_card(page, "Card");

    int ok = btn.base.root != NULL && card.base.root != NULL;
    printf("vqe_smoke_qeaf: %s theme, button %s, card %s\n",
           theme.dark ? "dark" : "light", btn.base.root ? "ok" : "missing",
           card.base.root ? "ok" : "missing");

    vqe_node_delete(page);
    return ok ? 0 : 1;
}
