/**
 * @file backdrop.h
 * @brief The showcase wallpaper a glass skin is designed to sit on.
 *
 * A glass skin is the one case where the host has to supply something: a
 * frosted pane samples what is behind it, and a flat canvas gives it nothing
 * to refract. The engine exposes the hook (`vqe_display_set_backdrop`) but not
 * a wallpaper, because a real application's wallpaper is the user's photo.
 *
 * This is a *showcase* backdrop, not a design token: a diagonal field plus
 * four saturated blooms, chosen so two panes over different parts of the page
 * look like two different pieces of glass. Tools that want to show the glass
 * skin at its best include this and return false for every other skin.
 *
 * Shared rather than copied because two renderers needed it and a second copy
 * would drift from the first.
 */

#ifndef VQG_TOOLS_BACKDROP_H
#define VQG_TOOLS_BACKDROP_H

#include "vqg/vqg.h"
#include "vqe_internal.h"

/**
 * Paint the wallpaper. Call only when the current skin has `shape.glass > 0`.
 */
static inline void vqg_backdrop_draw(vqe_canvas_t * canvas, int32_t w, int32_t h)
{
    vqg_color_t base = vqg_color_of(VQG_ROLE_CANVAS);
    vqg_color_t a = vqg_color_of(VQG_ROLE_ACCENT);
    vqg_color_t b = vqg_color_of(VQG_ROLE_INFO);
    vqg_color_t c = vqg_color_of(VQG_ROLE_NEGATIVE);
    vqg_color_t p = vqg_color_of(VQG_ROLE_POSITIVE);

    vqe_area_t all = { 0, 0, w - 1, h - 1 };
    vqe__canvas_fill(canvas, all, base);

    /* A diagonal field built from wide bands, so the page has a direction
     * instead of a flat average. */
    for(int32_t y = 0; y < h; y += 4) {
        for(int32_t x = 0; x < w; x += 4) {
            float t = (float)(x + y) / (float)(w + h);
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
        { w * 14 / 100, h *  4 / 100, w * 48 / 100, a, 190 },
        { w * 96 / 100, h * 26 / 100, w * 44 / 100, b, 165 },
        { w * 22 / 100, h * 88 / 100, w * 52 / 100, c, 125 },
        { w * 86 / 100, h * 70 / 100, w * 34 / 100, p, 120 },
        { w * 52 / 100, h * 46 / 100, w * 30 / 100, b,  95 },
    };

    for(size_t i = 0; i < sizeof(blobs) / sizeof(blobs[0]); i++)
        vqe__canvas_circle(canvas, blobs[i].x, blobs[i].y, blobs[i].r,
                           blobs[i].tint, blobs[i].opa);
}

#endif /* VQG_TOOLS_BACKDROP_H */
