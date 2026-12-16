/**
 * @file demo.c
 * @brief Standalone AMBER page rendered headlessly to a PPM image.
 *
 * Build from the repository root:
 *
 *     ./build.sh demo                    -> out/demo.ppm
 *
 * Build from the packaged library with only the public headers and the
 * static archive:
 *
 *     gcc -std=c99 -O2 -Iinclude examples/demo.c lib/libvqg.a -lm -o demo
 *     ./demo demo.ppm                    (run from the package root so that
 *                                         engine/fonts is found)
 */

#include "amber/amber.h"

#include <stdint.h>
#include <stdio.h>

#define DEMO_W 420
#define DEMO_H 420

static int write_ppm(const char * path, const uint32_t * fb, int w, int h)
{
    FILE * f = fopen(path, "wb");
    if(!f) {
        fprintf(stderr, "demo: cannot write %s\n", path);
        return 0;
    }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for(int i = 0; i < w * h; i++) {
        uint8_t rgb[3] = {
            (uint8_t)((fb[i] >> 16) & 0xff),
            (uint8_t)((fb[i] >> 8) & 0xff),
            (uint8_t)(fb[i] & 0xff)
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 1;
}

int main(int argc, char ** argv)
{
    const char * out = argc > 1 ? argv[1] : "demo.ppm";
    static uint32_t fb[DEMO_W * DEMO_H];

    amber_font_dir("engine/fonts");       /* shared Montserrat face */

    amber_theme_t theme = amber_theme_dark();
    amber_theme_use(&theme);

    vqe_node_t * page = vqe_node_new(NULL);
    page->style.w = DEMO_W;
    page->style.h = DEMO_H;
    page->style.bg = theme.canvas;
    page->style.bg_opa = 255;
    page->style.pad_top = page->style.pad_bottom = 24;
    vqe_node_set_flow(page, VQE_FLOW_COLUMN, VQE_ALIGN_CENTER,
                      VQE_ALIGN_CENTER, 0);

    amber_card_t card = amber_card(page, 320, 360);
    amber_ring_t ring = amber_ring(card.body, 132, 16, 68);
    (void)ring;
    amber_slider_t slider = amber_slider(card.body, 260, 54);
    (void)slider;
    amber_row_t row = amber_row(card.body, 260, "Pulse", "Resting 64 bpm", "72");
    (void)row;
    amber_pill_t pill = amber_pill(card.body, "Start", AMBER_PILL_GLOW, 150, 44);
    (void)pill;

    vqe_display_t * d = vqe_display_create(DEMO_W, DEMO_H, fb);
    vqe_display_set_root(d, page);
    vqe_display_refresh(d);

    int ok = write_ppm(out, fb, DEMO_W, DEMO_H);
    if(ok) printf("wrote %s (%dx%d)\n", out, DEMO_W, DEMO_H);

    vqe_display_free(d);
    vqe_node_delete(page);
    return ok ? 0 : 1;
}
