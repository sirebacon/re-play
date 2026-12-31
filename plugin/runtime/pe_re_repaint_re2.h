#ifndef PE_RE_REPAINT_RE2_H
#define PE_RE_REPAINT_RE2_H
#include "pe_re2_decomp.h"
#include "pe_re_repaint.h"
#include "pe_re_scd.h"
/* PeReGamePack.repaint and repaint_waits */
const PeReRepaint *pe_re2_repaint(unsigned kind, unsigned marks);
int pe_re2_repaint_waits(const PeReFlags *flags, unsigned kind);
#endif
