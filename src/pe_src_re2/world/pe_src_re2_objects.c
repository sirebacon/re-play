/* Resident Evil 2 room objects: the 3D props a room places (typewriters, boxes, items on the floor,
 * doors that swing). A room file's section 10 lists them, header byte 2 objects of (u32 texture
 * offset, u32 mesh offset); each mesh is an MD1 of one part with an 8-bit TIM, the same formats as
 * the player models, so they're read with re2_object_parse. Each becomes a one-bone Model
 * "object/<stage><room>-<n>" (the room's position for it is set by its script). Read only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pe_imp_pictures.h"
#include "pe_imp_rdt.h"
#include "../pe_src_re2.h"
#include "pe_bytes.h"

static int read_objects(const uint8_t *rdt, uint32_t size, const char *path, PeImpSink *sink, char *why, size_t n) {
    uint32_t stage, room, player, at, len;
    if (pe_imp_re_room_name(PE_IMP_RE2, path, &stage, &room, &player) || size < 8 ||
        pe_imp_rdt_section(rdt, size, 10, &at, &len))
        return 0;
    uint32_t count = rdt[2];
    if ((uint64_t)count * 8 > len) count = len / 8;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t tim = pe_le32(rdt + at + 8 * i), md1 = pe_le32(rdt + at + 8 * i + 4);
        if (!md1 || md1 >= size || !tim || tim >= size) continue;      /* an empty slot */
        PeImpModel *m = calloc(1, sizeof *m);
        if (!m) { if (why && n) snprintf(why, n, "out of memory"); return -1; }
        char quiet[120];
        if (re2_object_parse(rdt, size, md1, tim, m, quiet, sizeof quiet)) { free(m); continue; }   /* not one we read */
        char id[40], name[48];
        snprintf(id, sizeof id, "object/%x%02x-%u", (unsigned)stage + 1, (unsigned)room, (unsigned)i);
        snprintf(name, sizeof name, "Room %u-%02X object %u", (unsigned)stage + 1, (unsigned)room, (unsigned)i);
        if (pe_imp_emit(sink, PE_IMP_MODEL, id, name, m)) {
            if (why && n) snprintf(why, n, "couldn't catalog %s", id);
            return -1;
        }
    }
    return 0;
}

const PeImpReader g_re2_objects_ps1 = {
    .api = {PE_IMP_API_VERSION, sizeof(PeImpReader)},
    .game = "re2", .platform = "ps1", .format = "rdt-objects",
    .version = 1, .produces = PE_IMP_MODEL, .match = "PL?/RDT/ROOM*.RDT",
    .tags = "room object", .read = read_objects, .path_key = 1
};

/* The item box screen's frame, arrows and slot marks (ST_SUB01.C St_init_itembox): one 128 x 256 picture at 8 bits.
 * It isn't with the status screen's art but in each room that has an item box, as an object with a texture and no
 * mesh (Sce_Itembox names it), byte for byte the same in all of them. Read from room 1-0F, which both discs have.
 * Cataloged as Pictures "status/itembox"; the game shows it in the status sheet's last palette (CLUT row 0x1E7). */
static int read_box_screen(const uint8_t *rdt, uint32_t size, const char *path, PeImpSink *sink, char *why, size_t n) {
    (void)path;
    uint32_t at, len;
    if (size < 8 || pe_imp_rdt_section(rdt, size, 10, &at, &len)) return 0;
    for (uint32_t i = 0; i < rdt[2] && (i + 1) * 8 <= len; i++) {
        const uint32_t tim = pe_le32(rdt + at + 8 * i), mesh = pe_le32(rdt + at + 8 * i + 4);
        if (mesh || !tim || tim >= size) continue;
        const uint32_t bytes = pe_imp_tim_size(rdt + tim, size - tim);
        if (bytes != 8 + 12 + 512 + 12 + 128 * 256 || pe_le32(rdt + tim + 4) != 9 ||
            pe_le16(rdt + tim + 540) != 64 || pe_le16(rdt + tim + 542) != 256) continue;
        return pe_imp_emit_tims(sink, "status/itembox", "Item box screen", rdt + tim, bytes, 4, why, n);
    }
    return 0;
}

const PeImpReader g_re2_box_screen_ps1 = {
    .api = {PE_IMP_API_VERSION, sizeof(PeImpReader)},
    .game = "re2", .platform = "ps1", .format = "itembox-ui",
    .version = 1, .produces = PE_IMP_PICTURES, .match = "PL?/RDT/ROOM10F?.RDT",
    .tags = "status", .read = read_box_screen
};

/* COMMON/DOOR/DOORnn.DO2, the door transitions: after the sound bank (see pe_imp_door.c), the scene
 * at the next 2 KB boundary starts with u32 offsets of the door's MD1 mesh and its 8-bit TIM (from
 * the scene's start; then the animation). The model becomes "doormodel/<nn>" (55; 1 to 5 parts). */
static int read_door_model(const uint8_t *data, uint32_t size, const char *path, PeImpSink *sink, char *why, size_t n) {
    if (size < 16 + 32 || memcmp(data + 16, "pBAV", 4)) return 0;
    uint32_t vab = pe_le32(data + 16 + 12), scene = (16 + vab + 8 + 2047) & ~2047u;
    if (vab > size || scene + 8 > size) return 0;
    uint32_t md1 = scene + pe_le32(data + scene), tim = scene + pe_le32(data + scene + 4);
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char stem[16] = "", id[40], name[48];
    size_t k = 0;
    for (const char *c = base + 4; *c && *c != '.' && k + 1 < sizeof stem; c++) stem[k++] = (char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);
    stem[k] = 0;
    if (strncmp(base, "DOOR", 4) || !k || md1 >= size || tim >= size) return 0;
    PeImpModel *m = calloc(1, sizeof *m);
    if (!m) { if (why && n) snprintf(why, n, "out of memory"); return -1; }
    char quiet[120];
    if (re2_object_parse(data, size, md1, tim, m, quiet, sizeof quiet)) { free(m); return 0; }
    snprintf(id, sizeof id, "doormodel/%s", stem);
    snprintf(name, sizeof name, "Door model %s", stem);
    if (pe_imp_emit(sink, PE_IMP_MODEL, id, name, m)) {
        if (why && n) snprintf(why, n, "couldn't catalog %s", id);
        return -1;
    }
    return 0;
}

const PeImpReader g_re2_door_models_ps1 = {
    .api = {PE_IMP_API_VERSION, sizeof(PeImpReader)},
    .game = "re2", .platform = "ps1", .format = "door-model",
    .version = 1, .produces = PE_IMP_MODEL, .match = "COMMON/DOOR/DOOR*.DO2",
    .tags = "door", .read = read_door_model, .path_key = 1
};
