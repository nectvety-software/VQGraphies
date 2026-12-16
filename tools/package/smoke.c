/**
 * @file smoke.c
 * @brief Consumer-side smoke test for the packaged archive and headers.
 *
 * Built with only `-I<package>/include` and `<package>/lib/libvqg.a -lm`,
 * then run from the package root. Exits 0 only when the version matches, the
 * AMBER layer paints amber pixels and the QEAF layer links and runs.
 */

#include "amber/amber.h"
#include "qeaf/qeaf.h"
#include "vqg/vqg.h"

#include <stdio.h>
#include <string.h>

#define SW 220
#define SH 220

int main(void)
{
    static uint32_t fb[SW * SH];

    if(strcmp(vqg_version(), VQG_VERSION_STRING) != 0) {
        fprintf(stderr, "smoke: version mismatch\n");
        return 1;
    }

    amber_theme_t light = amber_theme_light();
    amber_theme_use(&light);

    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = SW;
    page->style.h = SH;
    page->style.bg = light.canvas;
    page->style.bg_opa = 255;
    page->style.pad_top = page->style.pad_left = 20;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_START,
                      VQE_ALIGN_START, 12);

    amber_pill_t pill = amber_pill(page, "OK", AMBER_PILL_FILL, 120, 44);
    amber_ring_t ring = amber_ring(page, 88, 12, 60);
    qeaf_theme_t qt = qeaf_theme_dark();

    vqe_display_t * d = vqe_display_create(SW, SH, fb);
    vqe_display_set_root(d, page);
    vqe_display_refresh(d);

    int amber_px = 0;
    for(int i = 0; i < SW * SH; i++) {
        uint32_t c = fb[i];
        int r = (int)((c >> 16) & 255), g = (int)((c >> 8) & 255),
            b = (int)(c & 255);
        if(r > 200 && g > 120 && b < 140) amber_px++;
    }

    int ok = pill.root != NULL && ring.root != NULL && qt.dark
             && amber_px > 300;
    printf("smoke: vqg %s, %d amber pixels\n", vqg_version(), amber_px);

    vqe_display_free(d);
    vqe_node_delete(page);
    return ok ? 0 : 1;
}
