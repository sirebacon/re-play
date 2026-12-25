#ifndef PE_RE_PAD_H
#define PE_RE_PAD_H
/* Whose a held button is. A button pressed on another screen (a box, a menu, the save screen, a movie, a
 * battle, the host's own room) is that screen's until it is let go: the Cross that closed it doesn't open the
 * door she stands at. One rule for every screen: the room asks for the pad each frame it has it, and a frame
 * it didn't ask in was somebody else's. */
#include <stdint.h>

typedef struct {
    uint16_t wait;                    /* held since another screen: not the room's yet */
    uint8_t asked, had;               /* asked for this frame; had the pad the frame before */
} PeRePadGate;

/* Before anything else in a frame. */
static inline void pe_re_pad_frame(PeRePadGate *g) { g->had = g->asked, g->asked = 0; }

/* The room's own buttons of `held`. `box`: a box is up over the room, and has the whole pad. After any other
 * screen the ones in `steer` (the pad's directions) go on counting: she may walk through a door and on. */
static inline uint16_t pe_re_pad_ours(PeRePadGate *g, uint16_t held, int box, uint16_t steer) {
    g->wait &= held;
    if (box) g->wait = held;
    else if (!g->had) g->wait |= held & (uint16_t)~steer;
    g->asked = !box;
    return held & (uint16_t)~g->wait;
}
#endif
