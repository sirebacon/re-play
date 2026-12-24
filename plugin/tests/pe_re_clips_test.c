/* The move sets a scene plays (pe_re_clips.h): Kendo's window attack asks for five people's moves every
 * frame, each on one of its own, and every set is read from the store once. */
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pe_re_clips.h"

static int s_reads;

static int read_moves(const char *store, const char *asset, PeImpAnimation *a, char *why, size_t n) {
    s_reads++;
    if (strstr(asset, "bad")) { snprintf(why, n, "no %s", asset); return -1; }
    *a = (PeImpAnimation){.bones = 1, .fps = 30, .moves = 2, .move = calloc(2, sizeof(PeImpMove))};
    a->move[1].frames = 3;
    a->move[1].data = calloc(3 * 6, sizeof(int16_t));
    a->move[1].speed = calloc(3 * 3, sizeof(int16_t));
    a->move[1].speed[3] = (int16_t)(strlen(store) * 100 + strlen(asset));
    return 0;
}

int main(void) {
    static const char *const k_scene[] = {"re2:enemy/em1f/own", "re2:enemy/em1f/sub0", "re2:enemy/em1f/sub1",
                                          "re2:enemy/em48/own", "re2:roomanim/101-0-p0", "re2:bad"};
    char why[80], id[40];
    pe_re_clips_reader(read_moves);
    for (int frame = 0; frame < 300; frame++)
        for (int k = 0; k < 6; k++) {
            const PeImpAnimation *a = pe_re_clips("one", k_scene[k], why, sizeof why);
            assert(k == 5 ? !a && !strcmp(why, "no re2:bad") : a && !why[0]);
            if (a) assert(a->move[1].speed[3] == (int)(300 + strlen(k_scene[k])));
        }
    assert(pe_re_clips_kept("one", k_scene[5]) && !pe_re_clips_kept("two", k_scene[0]) && !pe_re_clips_kept("one", "re2:x"));
    assert(s_reads == 6);                                   /* the one that can't be read too */
    assert(!pe_re_clips("one", "", why, sizeof why) && !pe_re_clips(NULL, "a", why, sizeof why) && s_reads == 6);

    /* the one in use stays while others come and go */
    const PeImpAnimation *kept = pe_re_clips("one", k_scene[0], why, sizeof why);
    for (int i = 0; i < 3 * PE_RE_CLIPS_KEPT; i++) {
        snprintf(id, sizeof id, "re2:roomanim/%d", i);
        assert(pe_re_clips("one", id, why, sizeof why));
        assert(pe_re_clips("one", k_scene[0], why, sizeof why) == kept);
    }
    assert(s_reads == 6 + 3 * PE_RE_CLIPS_KEPT);

    PeImpAnimation copy;
    assert(!pe_re_clips_copy(kept, &copy) && copy.moves == 2 && copy.bones == 1 && copy.fps == 30);
    assert(copy.move[1].frames == 3 && copy.move[1].speed != kept->move[1].speed && !copy.move[1].event);
    assert(copy.move[1].speed[3] == kept->move[1].speed[3] && !copy.move[0].data);
    pe_imp_animation_free(&copy);

    s_reads = 0;                                            /* another store, and a cleared one: read again */
    assert(pe_re_clips("another", k_scene[0], why, sizeof why)->move[1].speed[3] == (int)(700 + strlen(k_scene[0])));
    pe_re_clips_clear();
    assert(pe_re_clips("another", k_scene[0], why, sizeof why) && s_reads == 2);
    pe_re_clips_clear();
    printf("ok: a scene's move sets are each read once\n");
    return 0;
}
