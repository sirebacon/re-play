/* See pe_re_mount.h. Each game's mounts are in its battle rules (RE2's in pe_re_battle_re2.c). */
#include <stddef.h>
#include "pe_re_battle_rules.h"
#include "pe_re_mount.h"

const PeReMount *pe_re_mount_of(const char *game, unsigned rider_kind) {
    const PeReBattleRules *rules = pe_re_battle_rules(game);
    for (unsigned i = 0; rules && rules->mounts && i < rules->nmounts; i++)
        if (rules->mounts[i].rider == rider_kind) return &rules->mounts[i];
    return NULL;
}

int pe_re_mount_seat(const char *game, unsigned rider_kind, unsigned behaviour, int rider_slot, unsigned parent_kind,
                     int parent_slot) {
    const PeReMount *m = pe_re_mount_of(game, rider_kind);
    const int seat = rider_slot - parent_slot - 1;
    if (!m || m->parent != parent_kind || (behaviour & m->type_mask) != m->type) return -1;
    return seat >= 0 && seat < m->seats ? seat : -1;
}

const PeReBend *pe_re_bend_of(const char *game, unsigned kind) {
    const PeReBattleRules *rules = pe_re_battle_rules(game);
    for (unsigned i = 0; rules && rules->bends && i < rules->nbends; i++)
        if (rules->bends[i]->kind == kind) return rules->bends[i];
    return NULL;
}

unsigned pe_re_lone_parts(const char *game, unsigned kind, unsigned now) {
    const PeReBattleRules *rules = pe_re_battle_rules(game);
    for (unsigned i = 0; rules && rules->lone && i < rules->nlone; i++)
        if (kind >= rules->lone[i].from && kind <= rules->lone[i].to && (rules->lone[i].when & now)) return rules->lone[i].parts;
    return 0;
}

unsigned pe_re_lone_unseen(unsigned lone, unsigned count, int out, int (*outside)(void *ctx, unsigned part), void *ctx) {
    unsigned unseen = 0;
    for (unsigned b = 0; b < count && b < 32; b++)
        if (lone >> b & 1 ? outside(ctx, b) : out) unseen |= 1u << b;
    return unseen;
}
