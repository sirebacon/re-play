#ifndef PE_RE_REPAINT_RE2_H
#define PE_RE_REPAINT_RE2_H
#include "pe_re2_decomp.h"
#include "pe_re_repaint.h"
#include "pe_re_scd.h"
/* PeReGamePack.repaint and repaint_waits */
const PeReRepaint *pe_re2_repaint(unsigned kind, unsigned marks);
int pe_re2_repaint_waits(const PeReFlags *flags, unsigned kind);
/* Irons's (0x40) and Ben's (0x44, 0x46) bodies at stages 1 and 2 of a young G coming out of them (pe_re_carrier_re2.c) */
extern const PeReRepaint pe_re2_irons_opening[2], pe_re2_ben_opening[2];
#endif
