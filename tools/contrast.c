/**
 * @file contrast.c
 * @brief Verify that every skin's text/background pair meets WCAG AA.
 *
 * A skin is only worth having if it is readable. This walks every preset and
 * checks the pairs the components actually produce — plain ink on each
 * surface, soft and faint ink on the surfaces they are used over, on-accent
 * ink over the accent fill, and each tone's foreground over its own tint.
 *
 * Thresholds are WCAG 2.1 AA for normal text (4.5:1) and for large text /
 * non-text UI (3.0:1). A skin that misses either is a bug, not a taste
 * question, so the tool exits non-zero.
 *
 * Build:  ./build.sh contrast
 * Run:    ./build/contrast
 */

#include "vqg/vqg_skin.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/*============================================================================
 * WCAG RELATIVE LUMINANCE
 *===========================================================================*/

/** Linearise one 8-bit sRGB channel, per WCAG 2.1. */
static double linear(uint8_t v)
{
    double c = (double)v / 255.0;
    return (c <= 0.03928) ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);
}

static double luminance(vqg_color_t c)
{
    return 0.2126 * linear(c.r) +
           0.7152 * linear(c.g) +
           0.0722 * linear(c.b);
}

/** Contrast ratio, always >= 1. */
static double contrast_ratio(vqg_color_t a, vqg_color_t b)
{
    double la = luminance(a);
    double lb = luminance(b);
    double hi = la > lb ? la : lb;
    double lo = la > lb ? lb : la;
    return (hi + 0.05) / (lo + 0.05);
}

/*============================================================================
 * PAIRS
 *===========================================================================*/

typedef struct {
    vqg_role_t fg;
    vqg_role_t bg;
    double     need;   /**< 4.5 body text, 3.0 large text / UI  */
    const char * why;
} pair_t;

/** Pairs that components genuinely place on top of each other. */
static const pair_t PAIRS[] = {
    { VQG_ROLE_INK,        VQG_ROLE_SURFACE,    4.5, "body ink on card"      },
    { VQG_ROLE_INK,        VQG_ROLE_SURFACE_HI, 4.5, "ink on raised panel"   },
    { VQG_ROLE_INK,        VQG_ROLE_SURFACE_LO, 4.5, "ink in a field"        },
    { VQG_ROLE_INK,        VQG_ROLE_CANVAS,     4.5, "ink on page"           },
    { VQG_ROLE_INK_SOFT,   VQG_ROLE_SURFACE,    4.5, "secondary on card"     },
    { VQG_ROLE_INK_SOFT,   VQG_ROLE_SURFACE_LO, 4.5, "secondary in a field"  },
    { VQG_ROLE_INK_FAINT,  VQG_ROLE_SURFACE,    3.0, "hint on card"          },
    { VQG_ROLE_INK_FAINT,  VQG_ROLE_SURFACE_LO, 3.0, "placeholder in field"  },
    { VQG_ROLE_ON_ACCENT,  VQG_ROLE_ACCENT,     4.5, "label on accent"       },
    { VQG_ROLE_HAIRLINE,   VQG_ROLE_SURFACE,    1.2, "hairline is visible"   },
};

static const vqg_tone_t TONES[] = {
    VQG_TONE_ACCENT, VQG_TONE_POSITIVE, VQG_TONE_CAUTION,
    VQG_TONE_NEGATIVE, VQG_TONE_INFO
};

static const char * TONE_NAMES[] = {
    "neutral", "accent", "positive", "caution", "negative", "info"
};

int main(void)
{
    uint32_t skins = vqg_skin_preset_count();
    int failures = 0;
    int checks   = 0;

    if(skins == 0) {
        fprintf(stderr, "no skins registered\n");
        return 1;
    }

    /* vqg_color_of resolves against the current skin, so wear each in turn. */
    for(uint32_t i = 0; i < skins; i++) {
        const vqg_skin_t * skin = vqg_skin_preset_at(i);
        vqg_skin_wear_skin(skin);

        printf("%s (%s)\n", skin->name, skin->light ? "light" : "dark");

        for(size_t p = 0; p < sizeof(PAIRS) / sizeof(PAIRS[0]); p++) {
            double r = contrast_ratio(vqg_color_of(PAIRS[p].fg),
                                      vqg_color_of(PAIRS[p].bg));
            bool   ok = r >= PAIRS[p].need;
            checks++;
            if(!ok) failures++;

            printf("  %-4s %5.2f (need %.1f)  %s\n",
                   ok ? "ok" : "FAIL", r, PAIRS[p].need, PAIRS[p].why);
        }

        /* Chip / badge / tone ink over its own tinted fill. */
        for(size_t t = 0; t < sizeof(TONES) / sizeof(TONES[0]); t++) {
            vqg_color_t fill, ink;
            vqg_tone_pair(TONES[t], &fill, &ink);

            double r = contrast_ratio(ink, fill);
            bool   ok = r >= 4.5;
            checks++;
            if(!ok) failures++;

            printf("  %-4s %5.2f (need 4.5)  %s chip ink on tint\n",
                   ok ? "ok" : "FAIL", r, TONE_NAMES[TONES[t]]);
        }
    }

    printf("\n%d checks, %d failures across %u skins\n",
           checks, failures, (unsigned)skins);

    return failures == 0 ? 0 : 1;
}
