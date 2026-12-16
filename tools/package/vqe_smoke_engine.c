/**
 * @file vqe_smoke_engine.c
 * @brief Minimal consumer of the org.vqgraphies.engine .vqe package.
 *
 * Needs only `-Iinclude` and `lib/libvqe.a -lm`. Paints a 32x32 page and checks
 * that the framebuffer holds the page colour.
 */

#include "vqe.h"

#include <stdio.h>

#define W 32
#define H 32

int main(void)
{
    static uint32_t fb[W * H];

    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = W;
    page->style.h = H;
    page->style.bg = VQE_RGB(0x11, 0x22, 0x33);
    page->style.bg_opa = 255;

    vqe_display_t * d = vqe_display_create(W, H, fb);
    vqe_display_set_root(d, page);
    vqe_display_refresh(d);

    int ok = fb[0] == 0x112233 && fb[W * H - 1] == 0x112233;
    printf("vqe_smoke_engine: %s\n", ok ? "ok" : "framebuffer mismatch");

    vqe_display_free(d);
    vqe_node_delete(page);
    return ok ? 0 : 1;
}
