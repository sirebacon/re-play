/* Game-neutral scenes: see pe_enemy_stage.h */
#include "pe_enemy_stage.h"

#include <string.h>

void pe_stage_begin(PeStageRun *r) { r->at = 0, r->frame = 0; }
void pe_stage_next(PeStageRun *r) { r->at++, r->frame = 0; }

static void play(const char *clip, int role, const PeStage *s, PeStageDo *out) {
    if (!clip && !role) return;   /* the clip playing goes on */
    out->start = 1, out->clip = clip, out->role = clip ? -1 : role - 1, out->loop = s->loop, out->hold = s->hold;
}

int pe_stage_step(const PeStage *list, int n, PeStageRun *r, int clip_done, double coin, PeStageDo *out) {
    memset(out, 0, sizeof *out);
    while (list && r->at < n) {
        const PeStage *s = &list[r->at];
        if (r->frame > 0) {
            const int over = s->frames > 0 ? r->frame >= s->frames : s->frames == 0 && (s->hold || clip_done);
            if (over) {
                pe_stage_next(r);
                continue;
            }
            if (s->frames != 0 && clip_done && !s->loop && !s->hold) {   /* it plays again, or another */
                if (s->alt_in && (s->alt_clip || s->alt_role) && coin * s->alt_in < 1.0)
                    play(s->alt_clip, s->alt_role, s, out);
                else if (s->again_clip || s->again_role)
                    play(s->again_clip, s->again_role, s, out);
                else
                    play(s->clip, s->role, s, out);
            }
        } else {
            play(s->clip, s->role, s, out);
        }
        for (int c = 0; c < PE_STAGE_CUES && s->cue[c].what != PE_CUE_END; c++)
            if (s->cue[c].at == r->frame) out->cue[out->fired++] = &s->cue[c];
        out->stage = s;
        r->frame++;
        return 1;
    }
    return 0;
}
