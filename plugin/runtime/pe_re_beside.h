#ifndef PE_RE_BESIDE_H
#define PE_RE_BESIDE_H
/* What is saved beside the progress, as pe_re_save.h's section has no room left: what the run is ranked by
 * (pe_re_run.h), the points bought for the weapons (pe_re_plus.h) and what waits while somebody else is played
 * (pe_re_aside.h). One section for the three: the host has sixteen for every mod together, and Parasite Eve PC
 * 0.19's own mods leave RE-Play two. Version 1 was the run alone, with the points in a section of their own. */
#include <stdint.h>

#include "pe_re_aside.h"
#include "pe_re_plus.h"
#include "pe_re_run.h"

#define PE_RE_BESIDE_KEY PE_RE_RUN_KEY          /* the run's, so an older save's run is read */
#define PE_RE_BESIDE_VERSION 2
#define PE_RE_BESIDE_READER 1

typedef struct PeReBeside {
    uint8_t run[PE_RE_RUN_SIZE], plus[PE_RE_PLUS_SIZE], aside[PE_RE_ASIDE_SIZE];
    uint8_t whole;                              /* 0: an older save's run alone, whose points the host looks for */
} PeReBeside;

/* `p`'s three parts. */
void pe_re_beside_encode(const PeReProgress *p, PeReBeside *out);
/* And back. */
void pe_re_beside_decode(const PeReBeside *in, PeReProgress *p);
/* ReHostProgress.upgrade: version 1 into a zeroed PeReBeside. */
int pe_re_beside_upgrade(void *candidate, const void *old, unsigned size, unsigned version);

#endif
