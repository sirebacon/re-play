/* Room & battle 2D/3D sprite effects (ESP textures, VRAM subpage holding, billboard & flat quads).
 * Split from pe_re_stage.c so effect texture caching and rendering stay isolated from stage core. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_re_stage.h"
#include "pe_re_stage_internal.h"
#include "pe_re_session.h"
#include "pe_re_depth_pe1.h"
#include "pe_imp.h"
#include "pe_imp_rdt.h"
#include "pe_mod_host.h"
#include "pe_tex_api.h"

enum { EFFECT_BANK_SIZE = 24, EFFECT_PACKET_MAX = 256 };
#define PIC_W PE_STAGE_PIC_W
#define FIELD_H PE_STAGE_FIELD_H
#define FIELD_UI_OT_LAST PE_RE_PE1_UI_LAST
#define RE_UNITS_PER_PE_UNIT pe_re_stage_units_scale()
#define s_trace_scene pe_re_stage_trace_scene()
#define project_field_point pe_re_stage_project_point
#define link_quad pe_re_stage_link_quad
#define aya_joint_room pe_re_stage_aya_joint_room

static const PeImpRoomLogic *s_effect_room;
static PeReEffect s_effects[PE_RE_EFFECT_MAX];
static int s_effect_count;
typedef struct {
    PeImpRe2RoomEffect asset;
    const uint8_t *common_palette;
    unsigned u_origin, v_origin;
    uint8_t *frame_data;
    const uint16_t *pixels, *colours;          /* kept, to hold them again after the host took them back */
    unsigned width, height, words, palette_count;   /* width in texels, 0: not drawn */
    PeTexHold hold;
    uint8_t id;
} EffectTexture;
static EffectTexture s_effect_textures[EFFECT_BANK_SIZE];
static unsigned s_effect_texture_count;
static RenderTexturedQuad s_effect_packets[2][EFFECT_PACKET_MAX];

void pe_re_stage_effects_clear(void) {
    for (unsigned i = 0; i < s_effect_texture_count; i++) {
        pe_tex_drop(&s_effect_textures[i].hold);
        free(s_effect_textures[i].frame_data);
    }
    s_effect_texture_count = 0;
    s_effect_room = NULL;
    s_effect_count = 0;
}

static unsigned effect_word(const uint8_t *p) {
    return p[0] | (unsigned)p[1] << 8;
}

/* Hold an effect's picture in texture memory: 1, or 0 (logged) when there's no room. */
static int effect_texture_hold(EffectTexture *texture) {
    const PeTexRequest request = {
        .struct_size = sizeof request, .owner = "pe_re_play", .tag = "room effect", .scope = PE_TEX_SCOPE_ROOM,
        .flags = PE_TEX_FLAG_ALLOW_SUBPAGE, .bpp = PE_TEX_4BPP, .tex_w = (int)texture->words,
        .tex_h = (int)texture->height, .pixels = texture->pixels, .clut_count = (int)texture->palette_count,
        .cluts = texture->colours,
    };
    if (!pe_tex_hold(&texture->hold, &request)) {
        pe_mod_log("pe_re_play", "No texture memory for room effect 0x%02x: %s", texture->id, pe_tex_why_not());
        return 0;
    }
    if (s_trace_scene)
        pe_mod_log("pe_re_play", "Effect %02x in texture memory: %ux%u, page word 0x%04x at %u,%u, palette word 0x%04x",
                   texture->id, texture->words, texture->height, texture->hold.at.tpage, texture->hold.at.u_offset,
                   texture->hold.at.v_offset, texture->hold.at.clut_base);
    return 1;
}

static void load_effect_texture(EffectTexture *texture, const PeImpRoomLogic *logic, const PeReEffect *effect) {
    static uint16_t cropped[64 * PE_TEX_PAGE_H];
    const uint8_t *colours_bytes, *pixel_bytes;
    unsigned w, h, palettes;
    if (effect->common.page) {
        texture->asset = effect->common.sequence;
        unsigned left = 256, top = 256, right = 0, bottom = 0;
        for (unsigned i = 0; i < texture->asset.frame_count; i++) {
            PeImpRe2EffectFrame frame;
            if (pe_imp_re2_effect_frame(&texture->asset, i, &frame) || !frame.time || frame.time == 0xff) break;
            for (unsigned j = 0; j < frame.sprite_count; j++) {
                PeImpRe2EffectSprite sprite;
                if (pe_imp_re2_effect_sprite(&texture->asset, frame.first_sprite + j, &sprite)) continue;
                if (sprite.u < left) left = sprite.u;
                if (sprite.v < top) top = sprite.v;
                if (sprite.u + frame.size > right) right = sprite.u + frame.size;
                if (sprite.v + frame.size > bottom) bottom = sprite.v + frame.size;
            }
        }
        if (top >= bottom || left >= right) return;
        left &= ~3u;
        right = right >= 256 ? 256 : (right + 4) & ~3u;
        bottom = bottom >= 256 ? 256 : bottom + 1;
        w = (right - left) / 4;
        h = bottom - top;
        if (h > PE_TEX_PAGE_H) return;
        for (unsigned row = 0; row < h; row++) {
            const uint8_t *source = effect->common.page + (top + row) * 256 + left / 2;
            for (unsigned col = 0; col < w; col++) cropped[row * w + col] = effect_word(source + col * 2);
        }
        texture->u_origin = left;
        texture->v_origin = top;
        palettes = 1;
        pixel_bytes = (const uint8_t *)cropped;
        colours_bytes = effect->common.palette;
    } else {
        uint32_t size = 0;
        const uint8_t *rdt = pe_imp_logic_section(logic, PE_IMP_LOGIC_RDT0, NULL, &size);
        if (pe_imp_re2_room_effect(rdt, size, texture->id, &texture->asset)) return;
        const uint8_t *tim = texture->asset.tim;
        const unsigned clut_size = effect_word(tim + 8);
        if (tim[4] != 8 || clut_size < 44 || clut_size > texture->asset.tim_size - 20) return;
        const uint8_t *image = tim + 8 + clut_size;
        w = effect_word(image + 8), h = effect_word(image + 10);
        palettes = (clut_size - 12) / 32;
        pixel_bytes = image + 12;
        colours_bytes = tim + 20;
    }
    if (!w || w > 64 || !h || h > PE_TEX_PAGE_H || !palettes || palettes > PE_TEX_PALETTES_MAX) return;
    const size_t frames = texture->asset.frame_count * 8, sprites = texture->asset.sprite_count * 4;
    const size_t pixel_bytes_count = (size_t)w * h * sizeof(uint16_t);
    texture->frame_data = malloc(frames + sprites + pixel_bytes_count + palettes * 16 * sizeof(uint16_t));
    if (!texture->frame_data) return;
    memcpy(texture->frame_data, texture->asset.frames, frames);
    memcpy(texture->frame_data + frames, texture->asset.sprites, sprites);
    texture->asset.frames = texture->frame_data;
    texture->asset.sprites = texture->frame_data + frames;
    texture->asset.tim = NULL;
    uint16_t *saved_pixels = (uint16_t *)(texture->frame_data + frames + sprites);
    uint16_t *colours = saved_pixels + w * h;
    memcpy(saved_pixels, pixel_bytes, pixel_bytes_count);
    for (unsigned c = 0; c < palettes * 16; c++) {
        const unsigned rgb = effect_word(colours_bytes + c * 2);
        colours[c] = effect->common.page ? rgb : rgb ? rgb | 0x8000 : 0;
    }
    texture->pixels = saved_pixels;
    texture->colours = colours;
    texture->words = w;
    texture->height = h;
    texture->palette_count = palettes;
    if (effect_texture_hold(texture)) texture->width = w * 4;
}

static EffectTexture *effect_texture(const PeReEffect *effect) {
    for (unsigned i = 0; i < s_effect_texture_count; i++)
        if (s_effect_textures[i].id == effect->id && s_effect_textures[i].common_palette == effect->common.palette)
            return &s_effect_textures[i];
    return NULL;
}

void pe_re_stage_set_effects(const PeImpRoomLogic *logic, const PeReEffect *effects, int count) {
    if (logic != s_effect_room) {
        pe_re_stage_effects_clear();
        s_effect_room = logic;
    }
    for (int i = 0; i < count; i++) {
        if (effect_texture(&effects[i]) || s_effect_texture_count == EFFECT_BANK_SIZE) continue;
        EffectTexture *texture = &s_effect_textures[s_effect_texture_count++];
        *texture = (EffectTexture){.id = effects[i].id, .common_palette = effects[i].common.palette};
        load_effect_texture(texture, logic, &effects[i]);
        if (!texture->width) pe_mod_log("pe_re_play", "Cannot upload room effect 0x%02x", texture->id);
    }
    memcpy(s_effects, effects, (size_t)count * sizeof *effects);
    s_effect_count = count;
}

uint32_t pe_re_stage_battle_parts(unsigned slot) {
    uint32_t parts = 0;
    for (int i = 0; pe_re_stage_is_backdrop_on() && i < s_effect_count; i++)
        if ((s_effects[i].attachment & 0xe0) == 0xc0 && s_effects[i].target == slot) parts |= 1u << (s_effects[i].attachment & 31);
    return parts;
}

void pe_re_stage_effects_draw(RenderNativeTag *ordering, int slot, unsigned shade) {
    unsigned emitted = 0;
    for (int i = 0; i < s_effect_count; i++) {
        const PeReEffect *e = &s_effects[i];
        if (e->hidden) continue;
        EffectTexture *texture = effect_texture(e);
        if (!texture || !texture->width) continue;
        if (!pe_tex_held(&texture->hold) && !effect_texture_hold(texture)) {
            texture->width = 0;                      /* the host took it back and has no room now */
            continue;
        }
        const PeTexPlacement *at = &texture->hold.at;
        double screen[3];
        double x = e->x, y = e->y, z = e->z;
        double axis[2][3] = {{e->ax[0], e->ax[1], e->ax[2]}, {e->ay[0], e->ay[1], e->ay[2]}};   /* flat ones' x and y */
        if ((e->attachment & 0xe0) == 0xc0) {
            if (!pe_re_stage_pose_transform(e->target, 0, e->attachment & 31, &x, &y, &z, axis)) continue;
        } else if ((e->attachment & 0xe0) == 0xa0) {
            double ox = e->body_off[0], oy = e->body_off[1], oz = e->body_off[2];
            if (pe_re_stage_pose_transform(0, 1, e->attachment & 31, &ox, &oy, &oz, axis))
                x = ox, y = oy, z = oz;
        } else if (e->body_joint && (e->attachment & 0xe0) == 0x80) {
            /* on the player's body: Aya's own bone for that joint (else her origin, as sent) */
            double bone[3];
            if (aya_joint_room(e->body_joint - 1, bone))
                x = bone[0] + e->body_off[0], y = bone[1] + e->body_off[1], z = bone[2] + e->body_off[2];
        }
        if (pe_re_stage_battle_hides(x, z)) continue;
        const int projected = project_field_point(x, y, z, screen);
        if (s_trace_scene && e->frame == 0 && slot == 0)
            pe_mod_log("pe_re_play", "effect 0x%02x type 0x%02x %s%s, attachment 0x%02x target %u at %.0f,%.0f,%.0f: %s %.0f,%.0f",
                       e->id, e->type, e->common.page ? "common" : "room", e->flat ? " flat" : "", e->attachment, e->target, x, y, z,
                       projected ? "screen" : "not projected", projected ? screen[0] : 0.0, projected ? screen[1] : 0.0);
        if (!projected) continue;
        /* TRANS.C: the frame the effect's routines left in Anm_cnt */
        PeImpRe2EffectFrame frame;
        if (pe_imp_re2_effect_frame(&texture->asset, e->frame, &frame) || !frame.sprite_count) continue;
        /* TRANS.C: Esp_trans_main (facing the camera) Mag * Transx * H / (16 * SZ) over 0x10000 pixels a
         * texel; Esp_trans_3d (flat in the scene) Mag * (H >> 4) * Transx >> 24 room units a texel, along
         * axis, each corner then seen for itself. H is the cut's projection distance, SZ the depth.
         * Neither draws one nearer than 512. */
        const double sz = screen[2] * 4 * RE_UNITS_PER_PE_UNIT, proj = pe_re_stage_camera_distance();
        if (sz < 512) continue;
        const double size = e->flat ? ((int)proj >> 4) / 16777216.0 : proj / (16.0 * 65536.0 * sz);
        const double scale_x = size * e->mag * e->transx, scale_y = size * e->mag * e->transy;
        const unsigned palette = e->type >> 3;
        for (unsigned n = 0; n < frame.sprite_count && emitted < EFFECT_PACKET_MAX; n++) {
            PeImpRe2EffectSprite sprite;
            if (pe_imp_re2_effect_sprite(&texture->asset, frame.first_sprite + n, &sprite)) continue;
            if (sprite.u < texture->u_origin || sprite.v < texture->v_origin) continue;
            sprite.u -= texture->u_origin;
            sprite.v -= texture->v_origin;
            if (sprite.u >= texture->width || sprite.v >= texture->height) continue;
            /* the texels across: one fewer when flat or over twice the size, so the next picture's edge
             * doesn't show; the sprite itself keeps its full size. No RE2 routine reads the frame's
             * Hotx and Hoty (they're 0 in every room). */
            unsigned w = frame.size, h = frame.size;
            if (e->flat || scale_x >= 2) w--;
            if (e->flat || scale_y >= 2) h--;
            if (sprite.u + w >= texture->width) w = texture->width - 1 - sprite.u;
            if (sprite.v + h >= texture->height) h = texture->height - 1 - sprite.v;
            if (!frame.size || !w || !h) continue;
            int px[4], py[4];                             /* top left, top right, bottom left, bottom right */
            double near_depth = screen[2];
            int seen = 1;
            for (int k = 0; k < 4 && seen; k++) {
                const double dx = (sprite.x + (k & 1 ? frame.size : 0)) * scale_x;
                const double dy = (sprite.y + (k & 2 ? frame.size : 0)) * scale_y;
                double corner[3] = {screen[0] + dx, screen[1] + dy, screen[2]};
                if (e->flat)
                    seen = project_field_point(x + (axis[0][0] * dx + axis[1][0] * dy) / 4096,
                                               y + (axis[0][1] * dx + axis[1][1] * dy) / 4096,
                                               z + (axis[0][2] * dx + axis[1][2] * dy) / 4096, corner);
                if (!k) near_depth = corner[2];             /* sorted by its first corner */
                px[k] = (int)lround(corner[0]), py[k] = (int)lround(corner[1]);
            }
            if (!seen) continue;
            int left = px[0], right = px[0], top = py[0], bottom = py[0];
            for (int k = 1; k < 4; k++) {
                if (px[k] < left) left = px[k];
                if (px[k] > right) right = px[k];
                if (py[k] < top) top = py[k];
                if (py[k] > bottom) bottom = py[k];
            }
            if (right <= 0 || bottom <= 0 || left >= PIC_W || top >= FIELD_H || right == left || bottom == top) continue;
            RenderTexturedQuad *q = &s_effect_packets[slot][emitted++];
            *q = (RenderTexturedQuad){0};
            q->tag.length = 9;
            q->color.bytes.r = q->color.bytes.g = q->color.bytes.b = shade;
            /* TRANS.C: semi-transparent (0x2E) with its Tpage's blend when Be_flg has 0x1000, else
             * opaque (0x2C, its colour 0 still clear) */
            q->color.bytes.code = e->half ? 0x2e : 0x2c;
            q->tpage = pe_tex_face_page(at, (unsigned)e->abr << 5, 0);
            q->clut = pe_tex_face_clut(at, palette < texture->palette_count ? (int)palette : 0, 0);
            q->x0 = px[0], q->x1 = px[1], q->x2 = px[2], q->x3 = px[3];
            q->y0 = py[0], q->y1 = py[1], q->y2 = py[2], q->y3 = py[3];
            q->u0 = q->u2 = at->u_offset + sprite.u;
            q->u1 = q->u3 = at->u_offset + sprite.u + w;
            q->v0 = q->v1 = at->v_offset + sprite.v;
            q->v2 = q->v3 = at->v_offset + sprite.v + h;
            const int depth = (int)near_depth;
            link_quad(&ordering[depth > FIELD_UI_OT_LAST ? depth : FIELD_UI_OT_LAST + 1], q);
        }
    }
}
