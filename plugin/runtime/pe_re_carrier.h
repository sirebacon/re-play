#ifndef PE_RE_CARRIER_H
#define PE_RE_CARRIER_H
/* A person something comes out of, as its game's own code times it (PeReGamePack.carrier). While a clip of the room's
 * plays on them, frame by frame, two of their parts swell and shake (a key shape's weight, pe_re_shape.h), blood comes
 * in beats, their body is repainted in stages (pe_re_repaint.h) and the one inside is told, by its step, when to come
 * out. Once the clip is over a countdown of its own may do more of the same. A person placed already opened (a Type
 * bit) is drawn so from the start. PeReCarrierRule is a game's numbers for one kind of person; PeReCarrier is how far
 * one person has got. No game is named here. */
#include <stdint.h>
#include "pe_re_repaint.h"
#include "pe_re_shape.h"

/* What a beat does, on each frame from..to of the clip (or, after it, each value from..to of the countdown) for which
 * (frame - from) % every < lasting (every 0: each frame):
 *   WEIGHT  adds `by` to both parts' weight;
 *   FILL    adds `by` to both up to 4096, each held there; once the first part is full, no FILL beat does any more;
 *   BLOOD   blood `bit` at the first part, the person's facing turned by `turn`, from `at` plus `per` for each beat
 *           of this one before it (the first: none);
 *   PAINT   the body is repainted to stage `by` (1 up);
 *   SIGNAL  the one inside is set to step `by`;  NUDGE: its step goes up by `by`. */
enum { PE_RE_CARRIER_WEIGHT, PE_RE_CARRIER_FILL, PE_RE_CARRIER_BLOOD, PE_RE_CARRIER_PAINT, PE_RE_CARRIER_SIGNAL,
       PE_RE_CARRIER_NUDGE };
enum { PE_RE_CARRIER_STAGES = 2, PE_RE_CARRIER_NO_FRAME = 0xFFFF };
typedef struct {
    uint16_t from, to;
    uint8_t every, lasting;                        /* lasting 0: 1 */
    uint8_t what;                                  /* PE_RE_CARRIER_* */
    int16_t by, turn;
    uint32_t bit;
    int16_t at[3], per[3];
} PeReCarrierBeat;

typedef struct PeReCarrierRule {
    uint8_t part[2];                               /* the parts that swell: the first carries the rest (it places them) */
    uint8_t block;                                 /* the key shape of theirs that is blended in */
    uint8_t clip;                                  /* the room's move it plays (PE_RE_CLIP_ROOM) */
    uint8_t inside;                                /* the enemy slot of the one that comes out */
    uint8_t shows;                                 /* a part of theirs drawn only once it begins (or opened) */
    int16_t first_weight;                          /* both parts' weight as it starts */
    uint16_t countdown;                            /* the countdown's first value after the clip; 0: none */
    uint16_t opened;                               /* a Type bit that, set as it is placed, has it opened already */
    uint16_t opened_adds;                          /* Type bits that adds then */
    uint8_t beats, after;                          /* how many beats of `beat` are the clip's; the rest are the countdown's */
    const PeReCarrierBeat *beat;
    const PeReRepaint *paint[PE_RE_CARRIER_STAGES];/* each stage's repaint, laid over any the body has of its own */
} PeReCarrierRule;

enum { PE_RE_CARRIER_IDLE, PE_RE_CARRIER_CLIP, PE_RE_CARRIER_COUNTING, PE_RE_CARRIER_OVER };
typedef struct {
    const PeReCarrierRule *rule;                   /* NULL: this person carries nothing */
    uint8_t placed;                                /* the rule has looked at the Type it was placed with */
    uint8_t phase;                                 /* PE_RE_CARRIER_* */
    uint8_t stage;                                 /* the repaint it is at: 0 none */
    uint8_t full;                                  /* a FILL beat has filled the first part */
    uint8_t out;                                   /* its part `shows` is drawn */
    uint16_t count;                                /* the countdown's value now */
    uint16_t beaten[24];                           /* how many times each BLOOD beat has come */
} PeReCarrier;

/* What a frame asks of the person's room around it: blood and the one inside's step */
typedef struct {
    void *ctx;
    void (*blood)(void *ctx, unsigned part, const int ofs[3], uint32_t bit, int turn);
    int (*inside_step)(void *ctx, unsigned slot, int set, int by);   /* set >= 0: to it; else up by `by`; the step now */
} PeReCarrierHost;

/* A person newly placed with `rule` (NULL: none) */
void pe_re_carrier_reset(PeReCarrier *c, const PeReCarrierRule *rule);
/* The first frame it is placed with *type: opened already, its shape as its game leaves it then and the Type bits
 * that adds; otherwise its parts at weight 0. Once only; 1 when it was opened. */
int pe_re_carrier_place(PeReCarrier *c, PeReShape *s, uint16_t *type);
/* Its own routine begins (its game's order to it): the parts at first_weight, shown, and the clip's first frame next */
void pe_re_carrier_begin(PeReCarrier *c, PeReShape *s);
/* A frame of it: `frame` the clip's frame shown now (clip phase), `ended` 1 when that frame was its last. 1 while it
 * runs, this frame included. */
int pe_re_carrier_step(PeReCarrier *c, PeReShape *s, unsigned frame, int ended, const PeReCarrierHost *h);
/* The repaint its stage asks for now, or NULL */
const PeReRepaint *pe_re_carrier_paint(const PeReCarrier *c);
/* 1 when its rule's part `shows` is drawn now */
int pe_re_carrier_shown(const PeReCarrier *c);

#endif
