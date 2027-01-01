#ifndef PE_RE_SHADOW_H
#define PE_RE_SHADOW_H
/* The floor shadow each body of a game has of its own, before any script changes it: how big it is, where it lies
 * from the body, its darkness, and how it changes as the body rises off its ground or dies. A game says it for each
 * kind of body (its game pack's `shadow`); a room's script can still set one of its own (PeReLooks.shadow), which
 * then wins. No game is named here.
 *
 * A shadow is an oval of half extents half_x by half_z on the body's ground, turned as the body faces, its middle
 * off_x, off_z from the body (turned with it), taken from what is behind it in rgb (subtractive, 0x80 each a
 * game's plain shadow). */
#include <stdint.h>

enum {
    PE_RE_SHADOW_FLAT,         /* the same whatever the height */
    PE_RE_SHADOW_FADES_UP,     /* half * (reach - height) / reach, nothing at `reach` and above */
    PE_RE_SHADOW_NEAR_FAR      /* above `lift`: reach / ((height - lift + spread) / 2) each way; at `lift` and below: `low` */
};

typedef struct PeReShadowRule {
    int16_t half_x, half_z;        /* 0, 0: the body has none */
    int16_t off_x, off_z;
    uint8_t rgb[3];
    uint8_t unseen;                /* the game keeps one for it but never draws it */
    uint8_t height;                /* PE_RE_SHADOW_* */
    int32_t reach;                 /* FADES_UP: the height it is gone at; NEAR_FAR: the size's numerator */
    int16_t lift, spread, low;     /* NEAR_FAR only */
    struct {                       /* what it becomes once the body is dead (frames 0: it stays as it is) */
        uint8_t rgb[3];
        int8_t grow_x, grow_z;     /* added each frame, for `frames` frames */
        uint8_t frames;
        int16_t from_x, from_z;    /* its size on the frame of the death; 0, 0: as it was */
    } pool;
} PeReShadowRule;

typedef struct {
    int16_t half_x, half_z;
    uint8_t rgb[3];
} PeReShadowLook;

/* The shadow of a body with `rule` whose feet are `height` over its ground (the ground's y less its own, y growing
 * downward), `dead_frames` frames after it died (0 while it lives). 1 and `out` when there is one to draw, 0 when
 * there is none (no rule, none kept, unseen, or grown to nothing). */
int pe_re_shadow_look(const PeReShadowRule *rule, int height, unsigned dead_frames, PeReShadowLook *out);

#endif
