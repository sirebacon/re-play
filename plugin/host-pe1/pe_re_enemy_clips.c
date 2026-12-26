/* See pe_re_enemy_clips.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_enemy_build.h"
#include "pe_file_io.h"
#include "pe_re_enemy_clips.h"

#define TEXT 2048

static const char *set_of(const PeReBattleClip *c) { return c->set ? c->set : "own"; }

/* The clip's line in moves.txt, after its + (in the pack) or - (left out) */
static int line_of(const PeReBattleClip *c, char *out, size_t n) {
    int len = snprintf(out, n, "%s %s %u", c->name, set_of(c), c->move);
    for (unsigned i = 0; i < c->nthen; i++) len += snprintf(len < (int)n ? out + len : NULL, len < (int)n ? n - (size_t)len : 0, "+%u", c->then[i]);
    return len + snprintf(len < (int)n ? out + len : NULL, len < (int)n ? n - (size_t)len : 0, "\n");
}

/* The clip's moves joined into one: its frames' poses only. 0, or -1 when one isn't there */
static int join(const PeImpAnimation *from, const PeReBattleClip *c, PeImpMove *out) {
    const size_t words = 3 + 3 * (size_t)from->bones;
    memset(out, 0, sizeof *out);
    for (unsigned i = 0; i <= c->nthen; i++) {
        const unsigned move = i ? c->then[i - 1] : c->move;
        if (move >= from->moves || !from->move[move].frames) return -1;
        out->frames += from->move[move].frames;
    }
    if (!(out->data = malloc(words * out->frames * sizeof *out->data))) return -1;
    int16_t *at = out->data;
    for (unsigned i = 0; i <= c->nthen; i++) {
        const PeImpMove *m = &from->move[i ? c->then[i - 1] : c->move];
        memcpy(at, m->data, words * m->frames * sizeof *at);
        at += words * m->frames;
    }
    return 0;
}
static int put_in(PeEnemyPack *pack, const PeImpAnimation *moves, const PeReBattleClip *c, char *why, size_t n) {
    if (!c->nthen) return pe_enemy_add_clip(pack, moves, c->move, c->name, why, n);
    PeImpMove one;
    if (join(moves, c, &one)) return -1;
    PeImpAnimation joined = *moves;
    joined.moves = 1, joined.move = &one;
    const int in = pe_enemy_add_clip(pack, &joined, 0, c->name, why, n);
    free(one.data);
    return in;
}

static int path_of(const char *folder, const char *file, char *out, size_t n) {
    return snprintf(out, n, "%s/%s", folder, file) >= (int)n;
}

static int read_text(const char *path, char text[TEXT]) {
    FILE *f = pe_file_open(path, "rb");
    text[0] = 0;
    if (!f) return -1;
    text[fread(text, 1, TEXT - 1, f)] = 0;
    return fclose(f);
}

/* The pack, then what `path` says went into it: last, once it is all there */
static int write_pack(const PeEnemyPack *pack, const char *folder, const char *path, const char *text, char *why, size_t n) {
    pe_file_remove(path);
    if (pe_enemy_write(pack, folder, why, n)) return -1;
    FILE *f = pe_file_open(path, "wb");
    const int bad = !f || fputs(text, f) < 0;
    if ((f && fclose(f)) || bad) { snprintf(why, n, "can't write %s", path); return -1; }
    return 0;
}

int pe_re_enemy_clips_state(const char *folder, const PeReBattleClip *clips, unsigned count) {
    char path[1200], text[TEXT], line[160], why[160];
    if (!count) return PE_RE_CLIPS_CURRENT;
    if (path_of(folder, "moves.txt", path, sizeof path)) return PE_RE_CLIPS_MISSING;
    if (read_text(path, text)) return PE_RE_CLIPS_MISSING;
    PeEnemyPack pack;
    if (pe_enemy_pack_load(&pack, folder, why, sizeof why)) return PE_RE_CLIPS_STALE;
    int state = PE_RE_CLIPS_CURRENT;
    const char *at = text;
    for (unsigned i = 0; i < count && state == PE_RE_CLIPS_CURRENT; i++) {
        const int len = line_of(&clips[i], line, sizeof line);
        if (!*at || strncmp(at + 1, line, (size_t)len)) state = PE_RE_CLIPS_STALE;
        else if (*at == '+' && pe_enemy_pack_anim(&pack, clips[i].name) < 0) state = PE_RE_CLIPS_MISSING;   /* the game built it anew */
        else at += 1 + len;
    }
    if (state == PE_RE_CLIPS_CURRENT && *at) state = PE_RE_CLIPS_STALE;
    pe_enemy_pack_free(&pack);
    return state;
}

void pe_re_enemy_clips_forget(const char *folder) {
    char path[1200];
    if (!path_of(folder, "moves.txt", path, sizeof path)) pe_file_remove(path);
    if (!path_of(folder, "room.txt", path, sizeof path)) pe_file_remove(path);
}

int pe_re_enemy_clips_add(const char *folder, const PeReBattleClip *clips, unsigned count, PeReClipRead read,
                          void *ctx, char *why, size_t n) {
    PeEnemyPack pack;
    PeImpAnimation moves;
    const char *set = NULL;               /* the one read last: a kind's clips mostly share one */
    int have = 0, in = 0;
    char path[1200], text[TEXT] = "", line[160], ignore[160];
    size_t used = 0;
    if (path_of(folder, "moves.txt", path, sizeof path) || pe_enemy_pack_load(&pack, folder, why, (unsigned)n)) return -1;
    for (unsigned i = 0; i < count; i++) {
        if (!set || strcmp(set, set_of(&clips[i]))) {
            if (have) pe_imp_animation_free(&moves);
            set = set_of(&clips[i]);
            have = !read(ctx, set, &moves, ignore, sizeof ignore);
        }
        const int ok = pe_enemy_pack_anim(&pack, clips[i].name) >= 0 ||
                       (have && put_in(&pack, &moves, &clips[i], ignore, sizeof ignore) >= 0);
        const int len = line_of(&clips[i], line, sizeof line);
        if (len >= (int)sizeof line || used + (size_t)len + 2 > sizeof text) { snprintf(why, n, "too many moves"); in = -1; break; }
        used += (size_t)snprintf(text + used, sizeof text - used, "%c%s", ok ? '+' : '-', line);
        in += ok;
    }
    if (have) pe_imp_animation_free(&moves);
    if (in >= 0 && write_pack(&pack, folder, path, text, why, n)) in = -1;
    pe_enemy_pack_free(&pack);
    return in;
}

static void drop(PeEnemyPack *p, int at) {
    if (at < 0) return;
    free(p->anim[at].data), free(p->anim[at].event), free(p->anim[at].travel);
    memmove(&p->anim[at], &p->anim[at + 1], sizeof *p->anim * (size_t)(--p->anims - at));
    memset(&p->anim[p->anims], 0, sizeof *p->anim);
    for (int i = 0; i < PE_ANIM_ROLES; i++) p->role[i] -= p->role[i] > at;
    for (int i = 0; i < p->attacks; i++) p->attack[i].anim -= p->attack[i].anim > at;
}

int pe_re_enemy_clips_room(const char *folder, const PeReRoomClip *clips, unsigned count, PeReClipRead read,
                           void *ctx, char *why, size_t n) {
    PeEnemyPack pack;
    PeImpAnimation moves;
    char path[1200], old[TEXT], text[TEXT] = "", ignore[160];
    size_t used = 0;
    int in = 0;
    for (unsigned i = 0; i < count; i++) {
        const int len = snprintf(text + used, sizeof text - used, "%s %s\n", clips[i].name, clips[i].asset);
        if (len < 0 || (size_t)len >= sizeof text - used) { snprintf(why, n, "too many moves"); return -1; }
        used += (size_t)len;
    }
    if (path_of(folder, "room.txt", path, sizeof path) || pe_enemy_pack_load(&pack, folder, why, (unsigned)n)) return -1;
    read_text(path, old);
    for (unsigned i = 0; i < count; i++) in += pe_enemy_pack_anim(&pack, clips[i].name) >= 0;
    if (!strcmp(old, text) && in == (int)count) { pe_enemy_pack_free(&pack); return in; }
    for (char *at = old, *end; (end = strchr(at, '\n')); at = end + 1) {   /* the last room's */
        *end = 0;
        at[strcspn(at, " ")] = 0;
        drop(&pack, pe_enemy_pack_anim(&pack, at));
    }
    in = 0;
    for (unsigned i = 0; i < count; i++) {
        if (pack.anims == PE_ENEMY_MAX_ANIMS || read(ctx, clips[i].asset, &moves, ignore, sizeof ignore)) continue;
        in += pe_enemy_add_clip(&pack, &moves, 0, clips[i].name, ignore, sizeof ignore) >= 0;
        pe_imp_animation_free(&moves);
    }
    if (write_pack(&pack, folder, path, text, why, n)) in = -1;
    pe_enemy_pack_free(&pack);
    return in;
}
