/* RE2's Alligator's bite (pe_enemy_alligator_re2.h) */
#include "pe_enemy_alligator_re2.h"

/* How far a turn of `by` has gone after n of its `frames`: faster and faster (Em23_get_spd's steps added up), or slower
 * and slower (Em23_get_spd_r's) */
static int gathers(int frames, int n, int by) { return by * n * n / (frames * frames); }
static int settles(int frames, int n, int by) { return by - gathers(frames, frames - n, by); }

void pe_alligator_jaws(int count, int *neck, int *jaw) {
    static const struct { int frames, slows, neck, jaw; } k[] = {{4, 0, 20, -100}, {4, 1, 20, -100}, {3, 0, -20, 100}, {3, 1, -20, 100}};
    *neck = *jaw = 0;
    for (int i = 0, n = count + 1; i < 4 && n > 0; n -= k[i++].frames) {
        const int at = n < k[i].frames ? n : k[i].frames;
        *neck += k[i].slows ? settles(k[i].frames, at, k[i].neck) : gathers(k[i].frames, at, k[i].neck);
        *jaw += k[i].slows ? settles(k[i].frames, at, k[i].jaw) : gathers(k[i].frames, at, k[i].jaw);
    }
}
