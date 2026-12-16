/**
 * @file vqe_smoke_vqg.c
 * @brief Minimal consumer of the org.vqgraphies.vqg .vqe package.
 *
 * Needs `-Iinclude` and `lib/libvqg.a lib/libvqe.a -lm` (vqg first: it calls
 * into the engine).
 */

#include "vqg/vqg.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
    const char * ver = vqg_version();
    const vqg_skin_t * skin = vqg_skin_current();
    int md = vqg_gap(VQG_GAP_MD);
    int lg = vqg_gap(VQG_GAP_LG);

    int ok = ver != NULL && strcmp(ver, VQG_VERSION_STRING) == 0
             && skin != NULL && md > 0 && lg >= md;
    printf("vqe_smoke_vqg: vqg %s, %s skin, md gap %d\n", ver ? ver : "?",
           skin ? skin->name : "no", md);
    return ok ? 0 : 1;
}
