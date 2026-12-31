/* The save's second section (pe_re_beside.h). */
#include "pe_re_beside.h"

#include <string.h>

void pe_re_beside_encode(const PeReProgress *p, PeReBeside *out) {
    pe_re_run_encode(p, out->run);
    pe_re_plus_encode(p, out->plus);
    pe_re_aside_encode(p, out->aside);
    out->whole = 1;
}

void pe_re_beside_decode(const PeReBeside *in, PeReProgress *p) {
    pe_re_run_decode(in->run, p);
    pe_re_plus_decode(in->plus, p);
    pe_re_aside_decode(in->aside, p);
}

int pe_re_beside_upgrade(void *candidate, const void *old, unsigned size, unsigned version) {
    if (version != 1 || size != PE_RE_RUN_SIZE) return -1;
    memcpy(((PeReBeside *)candidate)->run, old, size);
    return 0;
}
