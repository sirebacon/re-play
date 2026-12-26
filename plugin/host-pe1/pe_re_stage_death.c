/* A game's death scene over the room or a battle in it (pe_re_diedemo.h): its camera and lights in place of the
 * room's, its fades, and the words from their picture, which goes where the room's was (it isn't shown any more). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_stage.h"
#include "pe_re_stage_internal.h"
#include "pe_re_diedemo.h"
#include "pe_imp_pictures.h"
#include "pe_mod_host.h"
#include "pe1/boot_display.h"
#include "pe1/render_packets.h"

typedef struct {
    RenderNativeTag tag;
    u8 r0, g0, b0, code; s16 x0, y0; u8 u0, v0; u16 clut;
    u8 r1, g1, b1, p1; s16 x1, y1; u8 u1, v1; u16 tpage;
    u8 r2, g2, b2, p2; s16 x2, y2; u8 u2, v2; u16 pad2;
    u8 r3, g3, b3, p3; s16 x3, y3; u8 u3, v3; u16 pad3;
} ShadedPiece;

static struct Death {
    PeReDieStep step;
    PeReDieCard card;
    int words;                                 /* the picture is up: 0 not yet, 1 yes, -1 it can't be */
    uint16_t pixels[PE_STAGE_PIC_W * PE_STAGE_PIC_H];
    ShadedPiece piece[2][PE_RE_DIE_QUADS];
    RenderModeTilePacket fade[2][2];
    StageFlatTile black[2];
} *s_death;

enum { WORDS_W = 128, WORDS_H = 192, COLOURS = 256 };   /* 256 x 192 at a byte a pixel, then its colours' row */

static unsigned le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }

static int read_words(const char *asset, uint16_t *out) {
    PeImpRoomLogic *pics = NULL;
    uint32_t size = 0;
    int ok = 0;
    if (!asset || pe_imp_catalog_pictures(pe_re_stage_store_path(), asset, &pics, NULL, 0) || !pics) return 0;
    const uint8_t *tim = pe_imp_picture_tim(pics, 0, &size);
    if (tim && size >= 20 && le32(tim) == 0x10 && (le32(tim + 4) & 0xF) == 9) {
        const uint32_t clut = le32(tim + 8);
        const uint8_t *image = clut >= 12 + 2 * COLOURS && clut <= size - 20 ? tim + 8 + clut : NULL;
        if (image && le16(image + 8) == WORDS_W && le16(image + 10) == WORDS_H &&
            (uint32_t)(image - tim) + 12 + 2 * WORDS_W * WORDS_H <= size) {
            for (int y = 0; y < WORDS_H; y++)
                for (int x = 0; x < WORDS_W; x++)
                    out[y * PE_STAGE_PIC_W + x] = (uint16_t)le16(image + 12 + 2 * (y * WORDS_W + x));
            for (int i = 0; i < COLOURS; i++) out[WORDS_H * PE_STAGE_PIC_W + i] = (uint16_t)le16(tim + 20 + 2 * i);
            ok = 1;
        }
    }
    free(pics);
    return ok;
}

void pe_re_stage_death_scene(const PeReDieStep *step, const char *picture) {
    if (!step) {
        pe_re_stage_death_end(1);
        return;
    }
    if (!s_death && !(s_death = calloc(1, sizeof *s_death))) return;
    s_death->step = *step;
    if (step->card) s_death->card = *step->card;
    else s_death->card.count = 0;
    s_death->step.card = NULL;
    if (!step->scene) return;
    pe_re_stage_look(step->eye, step->look, PE_RE_DIE_DISTANCE);
    if (s_death->words) return;
    s_death->words = read_words(picture, s_death->pixels) ? 1 : -1;
    if (s_death->words > 0) pe_re_stage_upload_picture(s_death->pixels);
    else pe_mod_log(NULL, "re play: no picture for the words of the death scene");
}

/* `restore`: the room goes on being shown, so its picture and camera come back */
void pe_re_stage_death_end(int restore) {
    if (!s_death) return;
    const int words = s_death->words;
    free(s_death);
    s_death = NULL;
    pe_re_stage_look(NULL, NULL, 0);
    if (restore && words > 0 && pe_re_stage_is_shown() && pe_re_stage_room_picture())
        pe_re_stage_upload_picture(pe_re_stage_room_picture());
}

int pe_re_stage_death_shown(void) { return s_death && s_death->step.scene; }
const struct PeReRoomLight *pe_re_stage_death_light(void) { return pe_re_stage_death_shown() ? &s_death->step.light : NULL; }

static void link_tile(RenderNativeTag *entry, RenderModeTilePacket *p, int blend, int level) {
    if (level <= 0) return;
    memset(p, 0, sizeof *p);
    SetDrawTPage(&p->mode, 0, 1, GetTPage(0, blend, 0, 0));
    SetTile(&p->tile);
    MargePrim(&p->mode, &p->tile);
    SetSemiTrans(&p->tile, 1);
    p->tile.r0 = p->tile.g0 = p->tile.b0 = (u8)(level > 255 ? 255 : level);
    p->tile.w = PE_STAGE_PIC_W, p->tile.h = PE_STAGE_FIELD_H;
    p->mode.tag.address = entry->address;
    entry->address = (uintptr_t)p;
}

static void link_piece(RenderNativeTag *entry, ShadedPiece *p, const PeReDieQuad *q) {
    memset(p, 0, sizeof *p);
    p->tag.length = 12;
    p->code = q->blend >= 0 ? 0x3E : 0x3C;
    p->clut = GetClut(PE_STAGE_VRAM_X, PE_STAGE_VRAM_Y + WORDS_H);
    p->tpage = GetTPage(1, q->blend >= 0 ? q->blend : 0, PE_STAGE_VRAM_X, PE_STAGE_VRAM_Y);
#define CORNER(n) \
    p->r##n = q->rgb[n][0], p->g##n = q->rgb[n][1], p->b##n = q->rgb[n][2], \
    p->x##n = q->x[n], p->y##n = (s16)(q->y[n] - PE_STAGE_PIC_TOP), p->u##n = q->u[n], p->v##n = q->v[n]
    CORNER(0);
    CORNER(1);
    CORNER(2);
    CORNER(3);
#undef CORNER
    p->tag.address = entry->address;
    entry->address = (uintptr_t)p;
}

/* The scene clears the fight's effects (Esp_die). PE's stay where they were, for its battle has stopped, and the camera
 * goes past them; PE draws them after the bodies, and as flat textured pieces, which neither a body nor what is held is. */
static struct { int slot; uintptr_t head[0x1000]; } s_bodies = {.slot = -1};
void pe_re_stage_death_bodies(const RenderNativeTag *ordering, int slot) {
    if (!pe_re_stage_death_shown()) return;
    s_bodies.slot = slot;
    for (int z = 0; z < 0x1000; z++) s_bodies.head[z] = ordering[z].address;
}
static void drop_effects(RenderNativeTag *ordering, int slot) {
    if (s_bodies.slot != slot) return;
    s_bodies.slot = -1;
    for (int z = 0; z < 0x1000; z++) {
        RenderNativeTag *before = &ordering[z];
        while (before->address && before->address != s_bodies.head[z]) {
            RenderNativeTag *t = (RenderNativeTag *)before->address;
            const u32 command = t->length ? *(const u32 *)(t + 1) >> 24 : 0;
            if ((command & 0xFC) == 0x2C || (command & 0xE0) == 0x60) before->address = t->address;
            else before = t;
        }
    }
}

/* What is linked into an entry last is drawn first: the fades go in before the words they lie over */
void pe_re_stage_death_draw(RenderNativeTag *ordering, int slot, int background) {
    if (!s_death || slot < 0 || slot > 1) return;
    const PeReDieStep *s = &s_death->step;
    if (s->scene) drop_effects(ordering, slot);
    link_tile(&ordering[0], &s_death->fade[slot][0], 2, s->dark);
    link_tile(&ordering[0], &s_death->fade[slot][1], 1, s->white);
    if (!s->scene) return;
    for (int i = s_death->card.count; s_death->words > 0 && i-- > 0;)
        link_piece(&ordering[0], &s_death->piece[slot][i], &s_death->card.quad[i]);
    StageFlatTile *t = &s_death->black[slot];
    *t = (StageFlatTile){.code = 0x60, .w = PE_STAGE_PIC_W, .h = PE_STAGE_FIELD_H};
    t->tag.length = 3;
    t->tag.address = ordering[background].address;
    ordering[background].address = (uintptr_t)t;
}
