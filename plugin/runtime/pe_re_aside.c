/* What the player carries, put aside while someone else is played. See pe_re_aside.h. */
#include "pe_re_aside.h"

#include <string.h>

#include "pe_bytes.h"
#include "re_host.h"

static int is_file(const PeReProgress *p, uint16_t item) { return p->slot_width && !p->slot_width(item); }

/* Everything but the files out of the pocket: into `out` (`most` of them), or gone */
static int empty_pocket(PeReProgress *p, PeReHeld *out, int most) {
    int kept = 0, n = 0;
    for (int i = 0; i < p->held; i++) {
        const PeReHeld h = p->pocket[i];
        if (is_file(p, h.item) || (out && n >= most)) p->pocket[kept++] = h;
        else if (out) out[n++] = h;
    }
    memset(&p->pocket[kept], 0, sizeof *p->pocket * (size_t)(p->held - kept));
    p->held = kept;
    return n;
}

/* `h` in front of the files, after the things before it: the pocket as it was, whatever it now has room for */
static void put_back(PeReProgress *p, int at, PeReHeld h) {
    if (p->held >= PE_RE_POCKET_MAX) return;
    memmove(&p->pocket[at + 1], &p->pocket[at], sizeof *p->pocket * (size_t)(p->held - at));
    p->pocket[at] = h;
    p->held++;
}

static PeReOwnedWeapon *owned(PeReProgress *p, uint16_t item) {
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) if (p->weapons[i].item == item) return &p->weapons[i];
    return NULL;
}

int pe_re_aside_put(PeReProgress *p, const PeReSubPlayer *sub) {
    PeReAside *a = &p->aside;
    if (a->on || !sub) return 0;
    if (a->due != PE_RE_ASIDE_BACK) memset(a, 0, sizeof *a), a->due = PE_RE_ASIDE_TAKE;
    else a->due = PE_RE_ASIDE_DONE;                      /* the host still has what it was given: it is all aside yet */
    a->on = 1, a->slots = (uint8_t)sub->pocket;
    a->held = empty_pocket(p, a->pocket, PE_RE_ASIDE_ITEMS);
    a->equipped = p->equipped_weapon;
    int n = 0;
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) {     /* what is in the item box stays there, but for a gun like hers */
        if (!p->weapons[i].item || (p->weapons[i].stored && p->weapons[i].item != sub->weapon.item)) continue;
        a->weapons[n++] = p->weapons[i];
        p->weapons[i] = (PeReOwnedWeapon){0};
    }
    p->equipped_weapon = 0;
    PeReOwnedWeapon *hers = sub->weapon.item ? owned(p, 0) : NULL;
    if (hers) *hers = sub->weapon, p->equipped_weapon = sub->weapon.item;
    for (unsigned i = 0; i < sub->count; i++) put_back(p, (int)i, sub->items[i]);
    return 1;
}

int pe_re_aside_back(PeReProgress *p) {
    PeReAside *a = &p->aside;
    if (!a->on) return 0;
    a->on = 0, a->slots = 0;
    a->due = a->due == PE_RE_ASIDE_TAKE ? PE_RE_ASIDE_DONE : PE_RE_ASIDE_BACK;   /* the host never gave its part up */
    empty_pocket(p, NULL, 0);
    for (int i = 0; i < PE_RE_OWNED_WEAPONS; i++) if (!p->weapons[i].stored) p->weapons[i] = (PeReOwnedWeapon){0};
    p->equipped_weapon = 0;
    for (int i = 0; i < a->held; i++) put_back(p, i, a->pocket[i]);
    for (int i = 0; i < PE_RE_OWNED_WEAPONS && a->weapons[i].item; i++) {
        PeReOwnedWeapon *to = owned(p, a->weapons[i].item);     /* one the other left in the box: it is this one now */
        if (!to) to = owned(p, 0);
        if (to) *to = a->weapons[i];
        if (to && to->item == a->equipped) p->equipped_weapon = a->equipped;
    }
    a->held = 0, a->equipped = 0;
    memset(a->pocket, 0, sizeof a->pocket), memset(a->weapons, 0, sizeof a->weapons);
    return 1;
}

static void empty_reserve(PeReAside *keep, const char *game, const ReHost *host) {
    ReRoundEntry in[PE_RE_ASIDE_AMMO];
    if (!RE_HOST_HAS(host, ammo_entries) || !RE_HOST_HAS(host, ammo_store)) return;
    const int n = host->ammo_entries(game, in, PE_RE_ASIDE_AMMO);
    for (int i = 0; i < n && i < PE_RE_ASIDE_AMMO; i++) {
        unsigned rounds = 0;
        if (!host->ammo_store(game, in[i].item, &rounds, NULL, 0) || !rounds || !keep) continue;
        keep->ammo[keep->ammos++] = (PeReHeld){in[i].item, (uint16_t)(rounds > 0xFFFF ? 0xFFFF : rounds)};
    }
}

int pe_re_aside_host(PeReProgress *p, const char *game, const ReHost *host) {
    PeReAside *a = &p->aside;
    const int due = a->due;
    const int life = RE_HOST_HAS(host, player_life) && RE_HOST_HAS(host, set_player_life);
    if (!due) return 0;
    a->due = PE_RE_ASIDE_DONE;
    if (due == PE_RE_ASIDE_TAKE) {                       /* ROOM.C: Pl_life, Pl_poison_down; then a whole Life, no poison */
        a->ammos = 0;
        empty_reserve(a, game, host);
        if (life) a->life = host->player_life(), a->poisoned = RE_HOST_HAS(host, player_poisoned) && host->player_poisoned();
        if (RE_HOST_HAS(host, player_heal)) host->player_heal();
    } else {
        empty_reserve(NULL, game, host);
        for (int i = 0; i < a->ammos; i++)
            if (RE_HOST_HAS(host, ammo_withdraw)) host->ammo_withdraw(game, a->ammo[i].item, a->ammo[i].count, NULL, 0);
        if (life && a->life > 0) host->set_player_life(a->life, a->poisoned);
        memset(a, 0, sizeof *a);
    }
    return 1;
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

enum { POCKET_AT = 12, GUNS_AT = POCKET_AT + 4 * PE_RE_ASIDE_ITEMS, AMMO_AT = GUNS_AT + 12 * PE_RE_OWNED_WEAPONS };

void pe_re_aside_encode(const PeReProgress *p, uint8_t out[PE_RE_ASIDE_SIZE]) {
    const PeReAside *a = &p->aside;
    memset(out, 0, PE_RE_ASIDE_SIZE);
    if (!a->on && !a->due) return;
    out[0] = 1, out[1] = (uint8_t)((a->on != 0) | (a->due & 3) << 1 | (a->poisoned != 0) << 3);
    put16(out + 2, a->equipped), out[8] = a->slots;
    put16(out + 4, (uint32_t)a->life & 0xFFFF), put16(out + 6, (uint32_t)a->life >> 16);
    for (int i = 0; i < a->held; i++)
        put16(out + POCKET_AT + 4 * i, a->pocket[i].item), put16(out + POCKET_AT + 2 + 4 * i, a->pocket[i].count);
    for (int i = 0; i < PE_RE_OWNED_WEAPONS && a->weapons[i].item; i++) {
        uint8_t *r = out + GUNS_AT + 12 * i;
        const PeReOwnedWeapon *w = &a->weapons[i];
        put16(r, w->item), put16(r + 2, w->loaded), put16(r + 4, (w->ammo_item & 0x7FFFu) | (w->stored ? 0x8000u : 0));
        for (int k = 0; k < 3; k++) put16(r + 6 + 2 * k, (uint16_t)w->plus[k]);
    }
    for (int i = 0; i < a->ammos; i++)
        put16(out + AMMO_AT + 4 * i, a->ammo[i].item), put16(out + AMMO_AT + 2 + 4 * i, a->ammo[i].count);
}

void pe_re_aside_decode(const uint8_t in[PE_RE_ASIDE_SIZE], PeReProgress *p) {
    PeReAside *a = &p->aside;
    memset(a, 0, sizeof *a);
    if (in[0] != 1) return;
    a->on = in[1] & 1, a->due = in[1] >> 1 & 3, a->poisoned = in[1] >> 3 & 1, a->equipped = (uint16_t)pe_le16(in + 2), a->slots = in[8];
    if (a->due > PE_RE_ASIDE_BACK) a->due = PE_RE_ASIDE_DONE;
    a->life = (int32_t)pe_le32(in + 4);
    for (int i = 0; i < PE_RE_ASIDE_ITEMS && pe_le16(in + POCKET_AT + 4 * i); i++)
        a->pocket[a->held++] = (PeReHeld){(uint16_t)pe_le16(in + POCKET_AT + 4 * i), (uint16_t)pe_le16(in + POCKET_AT + 2 + 4 * i)};
    for (int i = 0; i < PE_RE_OWNED_WEAPONS && pe_le16(in + GUNS_AT + 12 * i); i++) {
        const uint8_t *r = in + GUNS_AT + 12 * i;
        a->weapons[i] = (PeReOwnedWeapon){(uint16_t)pe_le16(r), (uint16_t)pe_le16(r + 2), (uint16_t)(pe_le16(r + 4) & 0x7FFFu),
                                          (uint8_t)(pe_le16(r + 4) >> 15), {0}};
        for (int k = 0; k < 3; k++) a->weapons[i].plus[k] = (int16_t)pe_le16(r + 6 + 2 * k);
    }
    for (int i = 0; i < PE_RE_ASIDE_AMMO && pe_le16(in + AMMO_AT + 4 * i); i++)
        a->ammo[a->ammos++] = (PeReHeld){(uint16_t)pe_le16(in + AMMO_AT + 4 * i), (uint16_t)pe_le16(in + AMMO_AT + 2 + 4 * i)};
}
