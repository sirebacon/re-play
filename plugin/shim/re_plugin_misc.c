/* What RE-Play's adapter called in its old branch of the game that has no counterpart in the
 * release: frame cost notes (the release keeps no frame cost log, so they go nowhere). */
#include <stdint.h>
#include "pe_frame_cost.h"
void pe_cost_note(int kind, uint32_t n) { (void)kind, (void)n; }
void pe_cost_place(const char *name) { (void)name; }
const char *pe_cost_place_get(uint32_t *serial) { if (serial) *serial = 0; return NULL; }

/* psyz's libgpu debug print, which its packet setters (prim.c) name */
#include <stdio.h>
int (*GPU_printf)(const char *fmt, ...) = printf;
