/* RE-Play's menus drawn into a picture (hosts/pe1/pe_re_ui_draw.c), with no window: item icons in the
 * status screen and the item box, the category tag when a game has none, the memory given back.
 * PE_TEST_RE2_DISC also draws them with the disc's own icons; PE_TEST_RE_UI_OUT=<folder> keeps the
 * pictures (.ppm). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__GLIBC__) && (__GLIBC__ > 2 || __GLIBC_MINOR__ >= 33)
#include <malloc.h>
#define HELD() mallinfo2().uordblks
#else
#define HELD() ((size_t)0)
#endif

#include <SDL3/SDL.h>
#include "pe_imp_logic.h"
#include "pe_imp_pictures.h"
#include "pe_imp.h"
#include "pe_re_inv.h"
#include "pe_re_item_rules.h"
#include "pe_re_menu.h"
#include "pe_re_save.h"
#include "pe_re_story.h"
#include "pe_re_ui_draw.h"
#include "pe_re_game_pack.h"
#include "pe_re_choice.h"
#include "pe_re_check.h"
#include "pe_re_told.h"
#include "pe_re_canvas.h"
#include "pe_re_skin.h"
#include "pe_ui_extra.h"
#include "pe_src_re2.h"
#include "re_host.h"
#include "pe_re_game_re2.h"

const ReHost *re_host(void) { return NULL; }

static int s_fail;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); s_fail++; } } while (0)

static void keep(const PeSurface *s, const char *name) {
    const char *folder = getenv("PE_TEST_RE_UI_OUT");
    char path[400];
    if (!folder || snprintf(path, sizeof path, "%s/%s.ppm", folder, name) >= (int)sizeof path) return;
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", s->w, s->h - 1);
    for (int i = 0; i < s->w * (s->h - 1); i++) fwrite(s->pixels + 4 * i, 1, 3, f);
    fclose(f);
}

/* pixels of about this colour in the picture */
static int count_near(const PeSurface *s, int r, int g, int b) {
    int n = 0;
    for (int i = 0; i < s->w * (s->h - 1); i++) {
        const uint8_t *p = s->pixels + 4 * i;
        n += abs(p[0] - r) < 6 && abs(p[1] - g) < 6 && abs(p[2] - b) < 6;
    }
    return n;
}

/* A record already decoded: items as flat squares, one colour each half. */
static void fake_icon(PeRePics *p, int index, uint8_t r, uint8_t g, uint8_t b) {
    uint8_t *px = malloc(40 * 30 * 4);
    for (int i = 0; i < 40 * 30; i++) px[4 * i] = r, px[4 * i + 1] = g, px[4 * i + 2] = b, px[4 * i + 3] = 255;
    p->pic[index].rgba = px, p->pic[index].w = 40, p->pic[index].h = 30;
}

static void pocket(PeReSession *s, const uint16_t *items, int n) {
    memset(s, 0, sizeof *s);
    for (int i = 0; i < n; i++) s->progress.pocket[i].item = items[i], s->progress.pocket[i].count = 1;
    s->progress.held = n;
}

static void test_rules(void) {
    const PeReItemRules *r = pe_re_item_rules("re2");
    CHECK(r && r->icon);
    if (!r || !r->icon) return;
    CHECK(r->icon(0, 0) == -1 && r->icon(0x68, 0) == -1);               /* nothing, a file */
    CHECK(r->icon(1, 0) == 1 && r->icon(1, 1) == -1);
    for (uint16_t i = 0x0E; i <= 0x12; i++) CHECK(r->icon(i, 0) == i && r->icon(i, 1) == i + 0x56 && r->slot_width(i) == 2);
    CHECK(r->icon(0x13, 1) == -1);
}

static void test_draw(void) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeSurface pic = {0};
    PeRePics icons = {0};
    const PeReItemRules *rules = pe_re_item_rules("re2");
    CHECK(pe_ui_font_ready());
    pocket(&s, (const uint16_t[]){1, 0x0F, 0x26}, 3);
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    pe_re_menu_open_status(&m, 0);
    pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
    CHECK(!strcmp(f.icons, "re2:items/icons") && f.rows[0].icon[0] == 1 && f.rows[1].icon[1] == 0x0F + 0x56);
    CHECK(f.rows[f.row_count - 1].icon[0] == -1);                       /* the map row is no item */

    PeReUiDraw d = {.store = "no-such-store", .icons = &icons};
    CHECK(pe_ui_surface_begin(&pic, 480, 380));
    pe_re_ui_draw(&pic, &f, 480, 380, 1, &d);
    CHECK(icons.asset[0] && !icons.record && !count_near(&pic, 255, 0, 255));   /* none imported: tags */
    keep(&pic, "status-tags");

    snprintf(icons.asset, sizeof icons.asset, "%s", f.icons);
    icons.record = calloc(1, 64);
    fake_icon(&icons, 1, 255, 0, 255), fake_icon(&icons, 0x0F, 0, 255, 255), fake_icon(&icons, 0x0F + 0x56, 255, 255, 0);
    icons.pic[0x26].bad = 1;                                             /* a damaged one: its tag */
    CHECK(pe_ui_surface_begin(&pic, 480, 380));
    pe_re_ui_draw(&pic, &f, 480, 380, 1, &d);
    const int one = count_near(&pic, 255, 0, 255), left = count_near(&pic, 0, 255, 255), right = count_near(&pic, 255, 255, 0);
    CHECK(one > 1000 && abs(one - left) < 60 && abs(one - right) < 60);  /* 40 x 30 each, the wide one twice that */
    keep(&pic, "status-made-up");
    pe_re_pics_clear(&icons);
    CHECK(!icons.record && !icons.asset[0] && !icons.pic[1].rgba);
    pe_ui_surface_free(&pic);
}

static void test_image(void) {
    PeSurface pic = {0};
    static const uint8_t two[8] = {255, 0, 0, 255, 0, 0, 255, 0};        /* red, then see-through */
    CHECK(pe_ui_surface_begin(&pic, 20, 10));
    pe_ui_draw_image(&pic, 0, 0, 20, 10, two, 2, 1);
    CHECK(count_near(&pic, 255, 0, 0) == 100 && pic.pixels[3] == 255 && pic.pixels[4 * 15 + 3] == 0);
    pe_ui_draw_image(&pic, -5, -5, 400, 400, two, 2, 1);                 /* past every edge */
    pe_ui_draw_image(&pic, 0, 0, 0, 10, two, 2, 1);
    pe_ui_surface_free(&pic);
}

static void put16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }

/* A session with a made-up room table: every page has rooms from the start of the table, room i a 10 x 10 square
 * at (20 i, 0), seen with flag i. */
static void made_up_map(PeReSession *s) {
    memset(s, 0, sizeof *s);
    s->game = pe_re_game_named("re2");
    uint8_t *t = s->exe_tables.map;
    for (unsigned i = 0; i < PE_IMP_EXE_MAP_ROOMS; i++) {
        uint8_t *e = t + 16 * i;
        e[2] = e[3] = 10, put16(e + 4, 20 * (i % 16)), e[12] = (uint8_t)i, e[13] = 31;
    }
    for (unsigned i = 0; i < PE_IMP_EXE_MAP_PAGES; i++) {
        uint8_t *e = t + 16 * PE_IMP_EXE_MAP_ROOMS + 8 * i;
        e[2] = 0x0A, e[3] = 0x80, e[4] = 4, e[5] = (uint8_t)i, put16(e + 6, i);
    }
    s->exe_tables.have_map = s->exe_tables_read = 1;
}

static void test_map_rules(void) {
    static PeReSession s;
    PeReMapView v;
    /* the game's room numbers: a stage's follow the one before's, and there are no gaps to fall in */
    CHECK(pe_re2_map_bit(0, 0) == 0 && pe_re2_map_bit(1, 0) == 0x1E && pe_re2_map_bit(4, 4) == 0x5D && pe_re2_map_bit(6, 4) == 0x7F);
    CHECK(pe_re2_map_bit(0, 0x1E) < 0 && pe_re2_map_bit(6, 5) < 0 && pe_re2_map_bit(7, 0) < 0);
    made_up_map(&s);
    s.stage = 0, s.room = 0x16, s.floor = 4;
    CHECK(pe_re_map_page(&s) == 3 && (s.floor = 1, pe_re_map_page(&s) == 2));
    s.stage = 5, s.room = 1;
    CHECK(pe_re_map_page(&s) == 16);
    s.progress.flags.work[PE_RE_WORK_ROOM_OLD] = 0x602;
    CHECK(pe_re_map_page(&s) == 13);
    s.stage = 6, s.room = 2;
    CHECK(pe_re_map_page(&s) == 18);
    pe_re_flag_set(&s.progress.flags, 4, 0x89, 1);
    CHECK(pe_re_map_page(&s) == 19 && pe_re_map_room(19, 3) == 0 && pe_re_map_room(3, 0x1B) == 14 && pe_re_map_room(5, 8) == 2);

    /* page 0: the player's room, one seen, nothing else until the map is found; then all, less what is hidden */
    made_up_map(&s);
    s.room = 1, s.x = -28000, s.z = -28000;
    s.facing = pe_re_facing_of(0x400);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, 3, 1);
    CHECK(!pe_re_map_view(&s, -1, &v) && v.on && v.page == 0 && v.count == 2 + 2);
    CHECK(v.piece[0].x == 20 && v.piece[0].now && v.piece[0].pal == 0x1F6 - 0x1EA && v.piece[1].x == 60 && v.piece[1].pal == 0x1F5 - 0x1EA);
    CHECK(v.arrow && v.heading == 2 && !v.arrow_x && !v.arrow_y);
    pe_re_flag_set(&s.progress.flags, 33, 0, 1);
    CHECK(!pe_re_map_view(&s, -1, &v) && v.count == 4 + 2 && v.piece[0].pal == 0x1F2 - 0x1EA);
    s.exe_tables.map[14] = 1;                                            /* room 0 not for Leon's scenario A */
    CHECK(!pe_re_map_view(&s, -1, &v) && v.count == 3 + 2);
    s.player = 1;
    CHECK(!pe_re_map_view(&s, -1, &v) && v.count == 4 + 2);
    /* locked doors: only with that page's map, until unlocked, and for who has them */
    {
        const uint8_t locks[4][8] = {{4, 0, 3, 1, 0x34, 1, 7, 0}, {5, 0, 0x40, 0, 9, 0, 9, 0}, {6, 0, 0x81, 0, 9, 0, 9, 0}, {7, 2, 0, 0, 9, 0, 9, 0}};
        memset(s.exe_tables.map_locks, 0xFF, sizeof s.exe_tables.map_locks);
        memcpy(s.exe_tables.map_locks, locks, sizeof locks);
        CHECK(!pe_re_map_view(&s, -1, &v) && !v.locks);                  /* imported before there were any */
        s.exe_tables.have_map_locks = 1;
        CHECK(!pe_re_map_view(&s, -1, &v) && v.locks == 2 && v.count == 4 + 2 + 2);
        const PeReMapPiece *a = &v.piece[6], *b = &v.piece[7];
        CHECK(a->u == 24 && a->v == 0xF8 && a->w == 8 && a->h == 8 && a->pal == 0x1FC - 0x1EA && a->x == 0x134 && a->y == 7 && b->u == 0x28);
        pe_re_flag_set(&s.progress.flags, PE_RE_FG_KEY, 4, 1);           /* unlocked */
        CHECK(!pe_re_map_view(&s, -1, &v) && v.locks == 1);
        CHECK(!pe_re_map_view(&s, 2, &v) && !v.locks);                   /* page 2's map isn't found */
        pe_re_flag_set(&s.progress.flags, 33, 2, 1);
        CHECK(!pe_re_map_view(&s, 2, &v) && v.locks == 1);
        pe_re_flag_set(&s.progress.flags, 33, 2, 0);
        pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 1, 1);        /* scenario B, as Claire, then as Leon */
        CHECK(!pe_re_map_view(&s, -1, &v) && !v.locks);
        s.player = 0;
        CHECK(!pe_re_map_view(&s, -1, &v) && v.locks == 1 && v.piece[v.count - 1].u == 0x20);
        pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 6, 1);        /* the special run has none */
        CHECK(!pe_re_map_view(&s, -1, &v) && !v.locks);
        pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 1, 0), pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 6, 0);
        s.player = 1;
    }
    /* another floor, once it's been on */
    CHECK(!pe_re_map_view(&s, 2, &v) && !v.arrow && !v.up && !v.down);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 3, 1);
    CHECK(!pe_re_map_view(&s, 2, &v) && v.up == 3 && !v.down);
    CHECK(pe_re_map_view(&s, 20, &v) < 0);
    put16(s.exe_tables.map + 16 * PE_IMP_EXE_MAP_ROOMS + 8 * 5, 0x7FF0);   /* a page pointing past the table */
    CHECK(pe_re_map_view(&s, 5, &v) < 0 && !v.on);
    s.exe_tables.have_map = 0;
    CHECK(pe_re_map_view(&s, -1, &v) < 0);
}

/* Tries door `d`, made the room's only one, from where it stands. */
static int take_through(PeReSession *s, const PeImpDoor *d) {
    PeImpRoomLogic *room = s->logic;
    PeImpDoor here = *d;
    char why[80];
    here.zone.sce = PE_RE_ZONE_DOOR;
    here.zone.x[0] = here.zone.x[1] = 0, here.zone.x[2] = here.zone.x[3] = 1000;
    here.zone.z[0] = here.zone.z[3] = 0, here.zone.z[1] = here.zone.z[2] = 1000;
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 1, 0, 0);
    pe_imp_logic_add_door(b, &here, 1);
    s->logic = pe_imp_logic_finish(b);
    const PeReChange c = pe_re_session_step(s, NULL, 500, 500, 1, why, sizeof why);
    free(s->logic);
    s->logic = room;
    return c == PE_RE_SAID;
}

/* "Items left": counted as the room has them, remembered for the map, said and shown only when it's on. */
static void test_items_left(void) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeReFieldPrompt say;
    char why[80];
    PeReMenuHostInfo host = {.map_pictures = 1};
    made_up_map(&s);
    s.stage = 1, s.room = 0;
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 1, 0, 0);
    const PeImpPickup pk[4] = {
        {.item = 0x23, .count = 1, .flag = 5, .zone = {.id = 1, .sce = PE_RE_ZONE_ITEM}},
        {.item = 0x23, .count = 1, .flag = 5, .zone = {.id = 2, .sce = PE_RE_ZONE_ITEM}},     /* the same one, from its other side */
        {.item = 0x26, .count = 1, .flag = 6, .zone = {.id = 3, .sce = PE_RE_ZONE_ITEM}},
        {.item = 0, .count = 0, .flag = 7, .zone = {.id = 4, .sce = PE_RE_ZONE_ITEM}},
    };
    pe_imp_logic_add_pickup(b, pk, 4);
    s.logic = pe_imp_logic_finish(b);
    CHECK(s.logic && pe_re_pickups_left(s.logic, &s.run, &s.progress) == 2);
    CHECK(pe_re_session_items_prompt(&s, &say) && !strcmp(say.label, "2 items still here") && !say.hint[0]);
    const unsigned here = (unsigned)pe_re2_map_bit(1, 0);
    pe_re_session_step(&s, NULL, 9000, 9000, 0, why, sizeof why);
    CHECK(pe_re2_room_left(&s.progress.flags, here) && !pe_re2_room_left(&s.progress.flags, here + 1));

    /* seen from another room: marked when the option is on only */
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    pe_re_menu_open_status(&m, 1);
    s.exe_tables.map[16 * 1 + 12] = (uint8_t)here;                       /* the page's room 1 is this one */
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, here, 1);
    for (int on = 0; on < 2; on++) {
        host.items_left = (uint8_t)on;
        pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
        int left = 0;
        for (int i = 0; i < f.map.count; i++) left += f.map.piece[i].left;
        CHECK(f.map.on && left == on && !!strstr(f.description, "(items left)") == on);
    }
    /* a door that has said which key it needs is named, and only that one; both can be switched off */
    memset(s.exe_tables.map_locks, 0xFF, sizeof s.exe_tables.map_locks);
    static const uint8_t two[3][8] = {{4, 2, 0, 0, 50, 0, 60, 0}, {5, 2, 1, 0, 90, 0, 60, 0}, {5, 2, 1, 0, 92, 0, 60, 0}};
    memcpy(s.exe_tables.map_locks, two, sizeof two);
    s.exe_tables.have_map_locks = 1;
    pe_re_flag_set(&s.progress.flags, 33, 2, 1);
    pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
    CHECK(f.map.locks == 3 && !f.map_keys);
    host.map_keys = 1;
    pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
    CHECK(f.map.locks == 3 && !f.map_keys);                              /* none tried yet */
    {
        const PeImpDoor far_side = {.lock_id = 0x84, .lock_type = PE_RE_LOCK_OTHER_SIDE, .zone = {.id = 9}};
        const PeImpDoor spade = {.lock_id = 0x85, .lock_type = 0x59, .zone = {.id = 8}};
        CHECK(take_through(&s, &far_side) && strstr(s.said, "other side"));
        pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
        CHECK(!f.map_keys);
        CHECK(take_through(&s, &spade) && strstr(s.said, "It needs the"));
    }
    pe_re2_room_left_set(&s.progress.flags, here, 1);
    pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
    CHECK(f.map_keys == 1 && f.map_key[0].x == 90 && f.map_key[0].y == 60 && strstr(s.said, f.map_key[0].name));   /* a wide door once */
    {
        static uint8_t kept[PE_RE_SAVE_SIZE];                            /* and it's in the save */
        static PeReSaved back;
        s.progress.flags.bits[PE_RE_FG_KEY][0] = 0;
        pe_re_save_encode(&s, 1, kept);
        CHECK(!pe_re_save_decode(kept, &back) && !memcmp(back.progress.flags.bits[PE_RE_FG_KEY], s.progress.flags.bits[PE_RE_FG_KEY], 16));
    }
    host.map_keys = 0;
    pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
    CHECK(!f.map_keys);
    host.map_keys = 1;
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_KEY, 5, 1);
    pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
    CHECK(!f.map_keys && f.map.locks == 1);                              /* unlocked: mark and name gone */
    /* the line under the map at its longest fits the panel (480 wide, 16 at each side, 11.5 text) */
    s.exe_tables.map_locks[0][0] = 4, s.exe_tables.map_locks[0][1] = 2;
    s.exe_tables.have_map_locks = 1;
    pe_re_flag_set(&s.progress.flags, 33, 2, 1);
    pe_re_menu_build_frame(&m, &inv, &s, pe_re_item_rules("re2"), &host, &f);
    CHECK(f.map.locks == 1 && strstr(f.description, "locked") && strstr(f.description, "Orange") && strstr(f.description, "(items left)"));
    const float wide = pe_ui_text_width(f.description, 11.5f);
    CHECK(wide > 100 && wide <= 480 - 2 * 16);
    printf("ok: \"%s\" is %.0f wide\n", f.description, (double)wide);
    char said[80];
    CHECK(!pe_re_take(&s.progress, s.logic, &pk[0], NULL, said, sizeof said));
    CHECK(pe_re_session_items_prompt(&s, &say) && !strcmp(say.label, "1 item still here"));
    CHECK(!pe_re_take(&s.progress, s.logic, &pk[2], NULL, said, sizeof said));
    CHECK(!pe_re_session_items_prompt(&s, &say) && !say.active);
    pe_re_session_step(&s, NULL, 9000, 9000, 0, why, sizeof why);
    CHECK(!pe_re2_room_left(&s.progress.flags, here));
    free(s.logic);
    /* no room's mark is another's, or a flag of the game's */
    PeReFlags g;
    for (unsigned bit = 0; bit < 128; bit++) {
        memset(&g, 0, sizeof g);
        pe_re2_room_left_set(&g, bit, 1);
        for (unsigned k = 0; k < 128; k++) CHECK(pe_re2_room_left(&g, k) == (k == bit));
        for (unsigned k = 0; k < 64; k++) CHECK(!pe_re_flag(&g, 33, k) && !pe_re_flag(&g, 35, k));
    }
}

/* A scene's map (St_map_hint): the page and the room of each of RE2's five hints, drawn as St_disp_map_rooms does, and
 * the menu that shows it. */
static void test_map_hint(void) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReMapView v;
    PeReMapHint h;
    /* St_init_map_rooms's Map_no by St.dm00, St_room_tbl's rooms; each room's stage is the one whose room lands there */
    static const uint8_t pages[5] = {5, 3, 5, 0x10, 3}, rooms[5] = {0x16, 0x0A, 0x1A, 0x07, 0x08};
    made_up_map(&s);
    for (unsigned i = 0; i < 5; i++) {
        CHECK(!pe_re_map_hint(&s, i, &h) && h.page == pages[i] && h.room == rooms[i]);
        s.stage = h.stage, s.room = h.room, s.floor = 0;
        CHECK(pe_re_map_page(&s) == h.page);
    }
    CHECK(pe_re_map_hint(&s, 5, &h) < 0 && pe_re_map_hint_view(&s, 5, &v) < 0 && !v.on);
    /* hint 1: page 3, room 0x0A its third. The player is in 1-0B on the same page, the page's map not found: her room
     * isn't drawn, no arrow, no other floor though both were opened; the story's room blinks to the not-been colour */
    made_up_map(&s);
    s.stage = 0, s.room = 0x0B;
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 2, 1), pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 4, 1);
    CHECK(!pe_re_map_view(&s, -1, &v) && v.page == 3 && v.arrow && v.up == 4 && v.down == 2);   /* the player's own */
    CHECK(!pe_re_map_hint_view(&s, 1, &v) && v.on && v.hint && v.page == 3 && !v.arrow && !v.up && !v.down);
    CHECK(v.count == 1 + 2 && v.piece[0].x == 40 && v.piece[0].now && v.piece[0].pal == 0x1F6 - 0x1EA &&
          v.piece[0].blink == 0x1F2 - 0x1EA && !v.piece[1].blink);
    pe_re_flag_set(&s.progress.flags, 32, 31, 1);                        /* the rooms' Map_c_flg (31) turned */
    CHECK(!pe_re_map_hint_view(&s, 1, &v) && v.piece[0].pal == 0x1FB - 0x1EA && v.piece[0].blink == 0x1F7 - 0x1EA);
    pe_re_flag_set(&s.progress.flags, 32, 31, 0);
    pe_re_flag_set(&s.progress.flags, 33, 3, 1);                         /* page 3's map found: the rest too, steady */
    CHECK(!pe_re_map_hint_view(&s, 1, &v) && v.count == 4 + 2 && v.piece[2].now && v.piece[2].blink);
    for (int i = 0; i < v.count; i++) CHECK(!!v.piece[i].blink == (i == 2) && (i == 2 || v.piece[i].pal == 0x1F2 - 0x1EA || i >= 4));

    /* the menu: the hint's page, only closing leaves it; a host with no pictures has that room's stage; no such hint,
     * the player's own map */
    const PeReItemRules *rules = pe_re_item_rules("re2");
    PeReMenuHostInfo host = {.map_pictures = 1};
    PeReInvState inv;
    PeReMenu m;
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    s.stage = 5, s.room = 3;                                             /* far from it, on page 14 */
    pe_re_menu_open_map_hint(&m, 3);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && f.map.hint && f.map.page == 16 && !f.map.arrow && !strncmp(f.title, "Map - ", 6) && strstr(f.description, "Marked red"));
    CHECK(pe_re_menu_confirm_in_frame(&m, &f));
    pe_re_menu_move_in_frame(&m, &f, -1);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && f.map.hint && f.map.page == 16);
    pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
    CHECK(!f.map.on && strstr(f.title, "Stage 6") && strstr(f.description, "points to"));
    pe_re_menu_open_map_hint(&m, 9);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && !f.map.hint && f.map.page == 14 && f.map.arrow);

    /* the blink: St_disp_map_rooms's steps from St_init_map_rooms's timer 10, on */
    memset(&f, 0, sizeof f);
    f.skin = pe_re_game_pack("re2")->skin;
    f.map.on = f.map.hint = 1;
    int timer = PE_RE_MAP_HINT_TIMER, sw = 1;
    for (unsigned step = 0; step < 5000; step++) {
        if (pe_re_ui_look(&f, step) != (unsigned)sw << 8) { CHECK(!"hint blink"); break; }
        if (sw) { if (timer < 10) sw = 0; timer -= 2; }
        else { if (timer >= 0x51) sw = 1; timer += 2; }
    }
}

static void test_map_menu(void) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeReMenuEvent ev;
    const PeReItemRules *rules = pe_re_item_rules("re2");
    PeReMenuHostInfo host = {.map_pictures = 1};
    made_up_map(&s);
    s.stage = 1, s.room = 0;                                             /* page 2 */
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 3, 1);
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    pe_re_menu_open_status(&m, 1);
    pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
    CHECK(!f.map.on && f.row_count > 0);                                 /* a host that can't: the list */
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && f.map.page == 2 && f.row_count > 0);
    pe_re_menu_move_in_frame(&m, &f, 1);                                 /* no floor down yet */
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.page == 2);
    pe_re_menu_move_in_frame(&m, &f, -1);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && f.map.page == 3 && !f.map.arrow);
    CHECK(pe_re_menu_confirm_in_frame(&m, &f));                          /* the list, and back */
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(!f.map.on && f.rows[0].action == PE_RE_MENU_ACT_MAP_PICTURE && !pe_re_menu_confirm_in_frame(&m, &f));
    pe_re_menu_select(&m, &inv, &s, rules, &host, 0, &ev);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && f.map.page == 2);
}

static int s_told;
static void told(void *user, const char *file, int line, const char *what) {
    (void)user;
    s_told++, printf("%s line %d: %s\n", file, line, what);
}
static const PeReSession *s_note_session;
static int note_title(uint16_t item, char *out, size_t n) { return pe_re_story_note_title(s_note_session->game->game, item, out, n); }

/* A story pack changes every note of the disc: each is found by its own name, shows the pack's title and all of its
 * pages, and the rest of the reader stays. Then the example pack's note, and long and crowded pages, as pictures. */
static void test_written_docs(const char *store, const PeReItemRules *rules, const PeReDocs *docs, PeReSession *s, PeRePics *art) {
    static PeReUiFrame f;
    static char text[60000];
    PeReInvState inv;
    PeReMenu m;
    PeReMenuEvent ev;
    PeSurface pic = {0};
    PeRePics icons = {0};
    const PeReMenuHostInfo host = {.docs = docs, .note = pe_re_story_note};
    PeReUiDraw d = {.store = store, .icons = &icons, .docs = art};
    size_t at = (size_t)snprintf(text, sizeof text, "format = 1\ngame = re2\n");
    for (int i = 0; i < docs->count; i++) {
        char name[48];
        pe_re_item_own_name(s->items, docs->doc[i].item, name, sizeof name);
        at += (size_t)snprintf(text + at, sizeof text - at, "[note %s]\ntitle = Note %d\n", name, i);
        for (int p = 0; p < 1 + i % 12; p++) at += (size_t)snprintf(text + at, sizeof text - at, "page = Page %d of note %d\nline =\nline = End.\n", p, i);
    }
    s_told = 0, s_note_session = s;
    pe_re_story_begin();
    CHECK(pe_re_story_add("all", "all.txt", text, at, told, NULL) == docs->count);
    pe_re_story_end(store, told, NULL);
    pe_re_item_renamer(note_title);
    CHECK(!s_told && pe_re_story_rules() == docs->count);
    pe_re_inv_reset(&inv);
    for (int i = 0; i < docs->count; i++) {
        char want[48];
        s->progress.held = 1, s->progress.pocket[0] = (PeReHeld){docs->doc[i].item, 1};
        pe_re_menu_init(&m);
        pe_re_menu_open_status(&m, 2);
        pe_re_menu_build_frame(&m, &inv, s, rules, &host, &f);
        snprintf(want, sizeof want, "Note %d", i);
        CHECK(!strcmp(f.rows[0].label, want));
        pe_re_menu_select(&m, &inv, s, rules, &host, 0, &ev);
        for (int p = 0; p < 1 + i % 12; p++) {
            pe_re_menu_build_frame(&m, &inv, s, rules, &host, &f);
            snprintf(want, sizeof want, "Page %d of note %d\n\nEnd.", p, i);
            CHECK(f.doc.on && f.doc.written && f.doc.page == p && f.doc.pages == 1 + i % 12 && !strcmp(f.doc.words, want));
            pe_re_menu_pane_in_frame(&m, &f, 1);
        }
    }
    *pe_re_story_switch() = 0;                                       /* off: the game's own */
    pe_re_menu_build_frame(&m, &inv, s, rules, &host, &f);
    CHECK(f.doc.on && !f.doc.written && strncmp(f.title, "Note", 4));
    *pe_re_story_switch() = 1;

    static const char crowded[] = "format = 1\ngame = re2\n[note 104]\npage = 0123456789012345678901234567890123456789012345678901234567890123456789 "
        "wider than a line\nline = Two\nline = Three\nline = Four\nline = Five\nline = Six\nline = Seven\nline = Eight\nline = Nine\nline = Ten\n"
        "line = Eleven: many lines and long ones on one page, so the letters have to be smaller than on the other pages for all of it to fit. "
        "Nothing may run past the bottom, or be left out, however much a writer puts here, up to the six hundred letters a page can hold.\nline = LAST\n";
    size_t size = 0;
    char *example = SDL_LoadFile(PE_RE_STORY_EXAMPLE, &size);
    CHECK(example);
    pe_re_story_begin();
    CHECK(pe_re_story_add("example", "pack.txt", example ? example : "", size, told, NULL) == 10);
    CHECK(pe_re_story_add("crowded", "crowded.txt", crowded, sizeof crowded - 1, told, NULL) == 1);
    pe_re_story_end(NULL, NULL, NULL);                               /* people need RE1 too: only the notes are looked at here */
    pe_re_story_begin();
    pe_re_story_add("example", "pack.txt", example ? example : "", size, NULL, NULL);
    pe_re_story_add("crowded", "crowded.txt", crowded, sizeof crowded - 1, NULL, NULL);
    pe_re_story_end(store, NULL, NULL);
    SDL_free(example);
    static const struct { uint16_t item; int page, small; } shown[] = {{0x6A, 0, 0}, {0x6A, 1, 0}, {0x6A, 0, 1}, {0x68, 0, 0}, {0x68, 0, 1}};
    for (size_t i = 0; i < sizeof shown / sizeof *shown; i++) {
        const float sc = shown[i].small ? 0.62f : 1.5f;
        const int pw = (int)(480 * sc), ph = (int)(380 * sc);
        char name[24];
        s->progress.pocket[0] = (PeReHeld){shown[i].item, 1};
        pe_re_menu_init(&m);
        pe_re_menu_open_status(&m, 2);
        pe_re_menu_select(&m, &inv, s, rules, &host, 0, &ev);
        pe_re_menu_build_frame(&m, &inv, s, rules, &host, &f);
        for (int p = 0; p < shown[i].page; p++) pe_re_menu_pane_in_frame(&m, &f, 1), pe_re_menu_build_frame(&m, &inv, s, rules, &host, &f);
        CHECK(f.doc.written && f.doc.page == shown[i].page);
        CHECK(pe_ui_surface_begin(&pic, pw, ph));
        pe_re_ui_draw(&pic, &f, pw, ph, sc, &d);
        snprintf(name, sizeof name, "note-%d", (int)i);
        keep(&pic, name);
    }
    pe_re_item_renamer(NULL);
    pe_re_story_begin();
    pe_re_pics_clear(&icons);
    pe_ui_surface_free(&pic);
}

/* The disc's files: every document's pages, its cover, and the reader as the player sees it. */
static void test_disc_docs(const char *store, const PeReItemRules *rules) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeSurface pic = {0};
    PeRePics art = {0}, icons = {0};
    static PeReDocs docs;
    CHECK(!pe_re_docs_read(&docs, "no-such-store", "re2") && !docs.count);
    CHECK(pe_re_docs_read(&docs, store, "re2") == 25);
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2"), s.store = store;
    CHECK(!pe_imp_catalog_itemtable(store, "re2:items/all", &s.items, NULL, 0));
    int pages = 0;
    for (int i = 0; i < docs.count; i++) {
        const PeReDoc *d = &docs.doc[i];
        unsigned w = 0, h = 0, cw = 0, ch = 0;
        CHECK(d->item == 0x68 + i && pe_re_docs_find(&docs, d->item) == d && d->pages >= 2);
        CHECK(pe_re_pics_get(&art, store, docs.asset, d->cover, &cw, &ch) && cw == 128 && ch == 256);
        for (int p = 0; p < d->pages; p++) CHECK(pe_re_pics_get(&art, store, docs.asset, d->first + p, &w, &h) && w == 256 && h < ch);
        pages += d->pages;
        pe_re_pics_keep(&art, -1, -1);
    }
    CHECK(pages == 166);
    pe_re_inv_reset(&inv);
    const PeReMenuHostInfo host = {.docs = &docs};
    PeReUiDraw d = {.store = store, .icons = &icons, .docs = &art};
    static const struct { uint16_t item; int page, small; } shown[] = {{0x68, 0, 0}, {0x68, 1, 0}, {0x72, 1, 0}, {0x6F, 1, 0}, {0x7F, 2, 0}, {0x68, 1, 1}};
    for (size_t i = 0; i < sizeof shown / sizeof *shown; i++) {
        const float sc = shown[i].small ? 0.62f : 1.5f;
        const int pw = (int)(480 * sc), ph = (int)(380 * sc);
        s.progress.held = 1, s.progress.pocket[0] = (PeReHeld){shown[i].item, 1};
        PeReMenuEvent ev;
        pe_re_menu_init(&m);
        pe_re_menu_open_status(&m, 2);
        pe_re_menu_select(&m, &inv, &s, rules, &host, 0, &ev);
        pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        for (int p = 0; p < shown[i].page; p++) {
            pe_re_menu_pane_in_frame(&m, &f, 1);
            pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        }
        CHECK(f.doc.on && f.doc.page == shown[i].page);
        CHECK(pe_ui_surface_begin(&pic, pw, ph));
        pe_re_ui_draw(&pic, &f, pw, ph, sc, &d);
        char name[24];
        snprintf(name, sizeof name, "doc-%d", (int)i);
        keep(&pic, name);
    }
    test_written_docs(store, rules, &docs, &s, &art);
    size_t held = 0;
    for (int open = 0; open < 100; open++) {                         /* opened and closed: nothing kept. The C library's */
        pe_re_pics_clear(&art);                                      /* small blocks settle in the first rounds; a block */
        if (open == 20) held = HELD();                               /* lost each time would be past 1 KB by the end */
        CHECK(open < 99 || HELD() <= held + 1024);
        CHECK(pe_re_pics_get(&art, store, docs.asset, 0, NULL, NULL) != NULL);
    }
    pe_re_pics_clear(&art), pe_re_pics_clear(&icons);
    pe_ui_surface_free(&pic);
    free(s.items);
    printf("ok: %d files, %d pages\n", docs.count, pages);
}

/* The disc's maps: every page drawn whole, and the Map tab as the player sees it. */
static void test_disc_maps(const char *store, const PeReItemRules *rules) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeReMapView v;
    PeReMapArt art = {0};
    PeSurface pic = {0};
    PeRePics icons = {0};
    const PeReMenuHostInfo host = {.map_pictures = 1};
    int w = 0, h = 0;
    CHECK(pe_re_map_art_there(store) && !pe_re_map_art_there("no-such-store"));
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2"), s.store = store;
    CHECK(!pe_imp_catalog_itemtable(store, "re2:items/all", &s.items, NULL, 0));
    CHECK(pe_re_session_exe_tables(&s) && s.exe_tables.have_map && s.exe_tables.have_map_locks);
    memset(s.progress.flags.bits[PE_RE_FG_MAP], 0xFF, 32);
    int locks = 0;
    for (int page = 0; page < PE_RE_MAP_PAGES; page++) pe_re_flag_set(&s.progress.flags, 33, (unsigned)page, 1);
    memset(s.progress.flags.bits[PE_RE_FG_MAP_OPENED], 0xFF, 4);
    for (int page = 0; page < PE_RE_MAP_PAGES; page++) {
        CHECK(!pe_re_map_view(&s, page, &v));
        const uint8_t *px = pe_re_map_art(&art, store, &v, &w, &h);
        CHECK(px && w > 60 && h > 40);
        locks += v.locks;
        for (int i = 0; i < v.count; i++) CHECK(v.piece[i].x >= 0 && v.piece[i].x + v.piece[i].w <= PE_RE_MAP_WIDE && v.piece[i].y + v.piece[i].h <= PE_RE_MAP_TALL);
        if (!px || !pe_ui_surface_begin(&pic, 640, 480)) continue;
        pe_ui_draw_image(&pic, 0, 0, (float)w * 2, (float)h * 2, px, w, h);
        char name[24];
        snprintf(name, sizeof name, "map-%02d", page);
        keep(&pic, name);
    }
    CHECK(locks == 13);                                                  /* all but the scenario B one */
    /* the police station's hall, some rooms seen, the floor's map found */
    memset(&s.progress, 0, sizeof s.progress);
    s.stage = 1, s.room = 0, s.x = 0, s.z = 0, s.facing = pe_re_facing_of(0xC00), s.floor = 1;
    const uint8_t been[] = {0, 1, 5, 6, 10, 12, 15};
    for (size_t i = 0; i < sizeof been; i++) pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, (unsigned)pe_re2_map_bit(1, been[i]), 1);
    pe_re_flag_set(&s.progress.flags, 33, 2, 1);
    pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 2, 1), pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 3, 1);
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    pe_re_menu_open_status(&m, 1);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map.on && f.map.arrow && f.map.up == 3 && f.map.locks == 6 && strstr(f.description, "locked"));
    for (int i = 0; i < f.map.count; i++) f.map.piece[i].left = f.map.piece[i].pal == 0x1F5 - 0x1EA && i > 8;   /* some with items left */
    /* every mark of the floor with its key known */
    static const uint8_t needs[][2] = {{4, 0x5B}, {5, 0x59}, {8, 0x5A}, {12, 0x5C}, {13, 0x5A}, {19, 0x5C},
                                       {9, 0x59}, {14, 0x5C}, {22, 0x5F}, {24, 0x62}, {21, 0x61}, {23, 0x61}};
    PeReMenuHostInfo named = host;
    named.map_keys = 1;
    for (size_t i = 0; i < sizeof needs / sizeof *needs; i++) pe_re_map_learn_key(&s, needs[i][0] | 0x80, needs[i][1]);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &named, &f);
    CHECK(f.map_keys == 6);
    for (int i = 0; i < f.map_keys; i++) CHECK(strstr(f.map_key[i].name, "Key") != NULL);
    PeReUiDraw d = {.store = store, .icons = &icons, .map = &art, .life = 45, .life_max = 60};
    for (int small = 0; small < 2; small++) {
        const float sc = small ? 0.62f : 1.5f;
        const int pw = (int)(480 * sc), ph = (int)(380 * sc);
        CHECK(pe_ui_surface_begin(&pic, pw, ph));
        pe_re_ui_draw(&pic, &f, pw, ph, sc, &d);
        CHECK(count_near(&pic, 107, 8, 8) > 200);                        /* her room, red */
        keep(&pic, small ? "maptab-small" : "maptab-large");
    }
    /* the other floors that have locked doors */
    static const uint8_t floors[][2] = {{3, 1}, {5, 1}, {13, 1}, {16, 2}, {17, 1}};
    static PeReUiFrame other;
    for (size_t i = 0; i < sizeof floors / sizeof *floors; i++) {
        pe_re_flag_set(&s.progress.flags, 33, floors[i][0], 1);
        pe_re_flag_set(&s.progress.flags, PE_RE_FG_STATUS, 1, floors[i][0] == 16);
        m.stack[m.depth - 1].map_page = (uint8_t)(floors[i][0] + 1);
        pe_re_menu_build_frame(&m, &inv, &s, rules, &named, &other);
        CHECK(other.map.page == floors[i][0] && other.map_keys == floors[i][1]);
        CHECK(pe_ui_surface_begin(&pic, 720, 570));
        pe_re_ui_draw(&pic, &other, 720, 570, 1.5f, &d);
        char name[24];
        snprintf(name, sizeof name, "keys-%02d", floors[i][0]);
        keep(&pic, name);
    }
    size_t held = 0;
    for (int open = 0; open < 50; open++) {
        pe_re_map_art_clear(&art);
        if (open == 1) held = HELD();
        CHECK(open < 2 || HELD() == held);
        CHECK(pe_re_map_art(&art, store, &f.map, &w, &h) != NULL);
    }
    pe_re_map_art_clear(&art);
    pe_re_pics_clear(&icons);
    pe_ui_surface_free(&pic);
    free(s.items);
    printf("ok: all 20 map pages draw from the disc\n");
}

/* The status screen's sheets as the disc stores them: both on either disc, the third only on some. */
static void test_disc_status(const char *store) {
    static const char *const k_sheet[] = {"re2:status/st0", "re2:status/st1", "re2:status/st1_"};
    static const uint32_t k_sum[][2] = {{0x8C1DB0AAu, 0xF9C74518u}, {0xAB9BFCF4u, 0xF9C74518u}, {0x8776BF8Fu, 0xF9C74518u}};   /* FNV-1a of the TIMs in the USA discs' files */
    for (int i = 0; i < 3; i++) {
        PeImpRoomLogic *l = NULL;
        if (pe_imp_catalog_pictures(store, k_sheet[i], &l, NULL, 0)) { CHECK(i == 2); continue; }
        uint32_t n[2] = {0}, more = 0;
        for (uint32_t k = 0; k < 2; k++) {
            unsigned w = 0, h = 0;
            const uint8_t *tim = pe_imp_picture_tim(l, k, &n[k]);
            uint8_t *rgba = tim ? pe_imp_tim_decode(tim, n[k], &w, &h) : NULL;
            CHECK(rgba && w == 256 && h == (k ? 72u : 256u));
            free(rgba);
            uint32_t sum = 2166136261u;
            for (uint32_t b = 0; tim && b < n[k]; b++) sum = (sum ^ tim[b]) * 16777619u;
            CHECK(sum == k_sum[i][k]);
        }
        CHECK(!pe_imp_picture_tim(l, 2, &more));
        printf("ok: %s: %u and %u bytes\n", k_sheet[i], (unsigned)n[0], (unsigned)n[1]);
        free(l);
    }
}

/* ---- a skin's whole window: RE2's map, files and system pages ---- */

/* The frame as a w x h window, kept as `name`. */
static void whole(PeSurface *pic, const PeReUiFrame *f, const PeReUiDraw *d, int w, int h, unsigned look, const char *name) {
    CHECK(pe_re_ui_window(f, d));
    CHECK(pe_ui_surface_begin(pic, w, h) && pe_re_ui_draw_window(pic, f, w, h, look, d));
    int see_through = 0;
    for (int i = 0; i < w * h; i++) see_through += pic->pixels[4 * i + 3] != 255;
    CHECK(!see_through);
    if (name) keep(pic, name);
}

/* The strip lines `top` to `end` of a picture: letters on a veil the room shows through, nothing over its edges. */
static void strip(PeSurface *pic, int w, int top, int end, const char *name) {
    int veil = 0, bright = 0, wrong = 0;
    for (int p = top * w; p < end * w; p++) {
        const uint8_t *q = pic->pixels + 4 * p;
        veil += q[3] > 0 && q[3] < 200, bright += q[3] == 255 && q[0] > 120;
        wrong += q[0] > q[3] || q[1] > q[3] || q[2] > q[3];
    }
    CHECK(end > top && !wrong && bright > 0 && veil > w * (end - top) / 2);
    if (name) keep(pic, name);
}

/* A room's messages and the lines along the top, in the game's letters. */
static int count_bright(const PeSurface *s, int w, int from, int to) {
    int n = 0;
    for (const uint8_t *p = s->pixels + (size_t)from * (size_t)w * 4, *e = s->pixels + (size_t)to * (size_t)w * 4; p < e; p += 4) n += p[0] > 120;
    return n;
}

static void test_words(const PeReSkinWindow *own, const PeReSkinArt *with) {
    static const int k_window[][2] = {{1280, 960}, {1920, 1080}, {320, 240}, {600, 900}, {3840, 2160}};
    char out[PE_RE_TOLD_MAX];
    PeReTold t;
    PeSurface pic = {0};
    CHECK(own->pages("\nAn old typewriter.\fI could save my progress\nif I had an {ink ribbon}.", with, out, sizeof out) &&
          !strcmp(out, "\nAn old typewriter.\fI could save my progress\nif I had an {ink ribbon}."));    /* the room's own stay */
    CHECK(own->pages("One line.\nAnother.\n", with, out, sizeof out) && !strcmp(out, "One line.\nAnother."));
    CHECK(own->pages("It's locked from the other side.", with, out, sizeof out) && !strchr(out, '\f'));
    CHECK(own->pages("These words are RE-Play's own and there are so many of them that they take a second page, "
                     "which is where the last of them are to be read.", with, out, sizeof out) && strchr(out, '\f'));
    int lines = 0, most = 0;
    for (const char *s = out; *s; s++) lines = *s == '\f' ? 0 : lines + (*s == '\n'), most = lines > most ? lines : most;
    CHECK(most == 1);                                                    /* two lines, clear of the mark */
    CHECK(!own->pages("C'est ferm\xC3\xA9.", with, out, sizeof out) && !own->pages("", with, out, sizeof out));
    own->pages("I could save my progress\nif I had an {ink ribbon}.\fNo.", with, out, sizeof out);
    for (size_t i = 0; i < sizeof k_window / sizeof *k_window; i++) {
        const int w = k_window[i][0], h = k_window[i][1];
        int top = -1, end = -1;
        char name[32];
        CHECK(pe_re_told_open(&t, out) && pe_ui_surface_begin(&pic, w, h));
        const Uint64 from = SDL_GetTicksNS();
        int steps = 0;
        for (; t.letters < t.all; steps++) {
            pe_re_told_step(&t, 0, 0, 0);
            CHECK(own->tell(&t, with, pic.pixels, w, h, &top, &end) && top > h / 2 && end == h);
        }
        printf("a message at %d x %d: %.1f ms a letter\n", w, h, (double)(SDL_GetTicksNS() - from) / 1e6 / steps);
        while (!pe_re_told_mark(&t)) pe_re_told_step(&t, 0, 0, 0);
        CHECK(own->tell(&t, with, pic.pixels, w, h, &top, &end));
        snprintf(name, sizeof name, "told-%d", w);
        strip(&pic, w, top, end, name);
        if (w == 1280) CHECK(count_near(&pic, 0, 165, 33) > 0);            /* the ribbon's colour */
        CHECK(pe_ui_surface_begin(&pic, w, h) && own->notice("Made the Remington M1100.", with, pic.pixels, w, h, &top, &end) && !top);
        if (w == 1280) CHECK(end * 100 <= h * 6);                           /* PE's screens leave this much of the top empty */
        snprintf(name, sizeof name, "notice-%d", w);
        strip(&pic, w, top, end, name);
        int longer = 0;
        CHECK(own->notice("Progress in this game won't be saved: the save's companion has no room.", with, pic.pixels, w, h, &top, &longer) && longer > end);
        /* a scene's: along the bottom, a long one higher than a short one, with the marks a word processor makes */
        int low = 0;
        CHECK(pe_ui_surface_begin(&pic, w, h) && own->caption("Barry: Hold it!", with, pic.pixels, w, h, &low, &end) && low > h * 3 / 4 && end == h);
        CHECK(count_bright(&pic, w, low, end) > 0);
        CHECK(pe_ui_surface_begin(&pic, w, h) &&
              own->caption("Barry: S.T.A.R.S. tried to warn them \xE2\x80\x94 and nobody listened\xE2\x80\xA6 Now the whole city\xE2\x80\x99s paying for it.", with,
                           pic.pixels, w, h, &top, &end) && top <= low && top > h / 2 && end == h);
        snprintf(name, sizeof name, "caption-%d", w);
        strip(&pic, w, top, end, name);
        /* the longest a pack can have (PeReCaption) still leaves the middle of the picture alone */
        char most[200];
        for (int k = 0; k < 199; k++) most[k] = k % 6 == 5 ? ' ' : 'n';
        most[199] = 0;
        CHECK(own->caption(most, with, pic.pixels, w, h, &top, &end) && top > h / 2);
    }
    int top, end;
    CHECK(!own->caption("Ferm\xC3\xA9", with, pic.pixels, 600, 900, &top, &end) && !own->caption("", with, pic.pixels, 600, 900, &top, &end) &&
          !own->caption("{Red}", with, pic.pixels, 600, 900, &top, &end));      /* the plain subtitle has these */
    CHECK(!own->notice("Ferm\xC3\xA9", with, pic.pixels, 600, 900, &top, &end));
    char lots[256];
    memset(lots, 'w', sizeof lots), lots[255] = 0;
    CHECK(!own->notice(lots, with, pic.pixels, 600, 900, &top, &end));            /* the host's own pop-up then */
    pe_ui_surface_free(&pic);
}

static void test_canvas(void) {
    static const int sizes[][2] = {{320, 240}, {640, 480}, {1280, 720}, {1440, 1080}, {1920, 1080}, {3440, 1440}, {600, 900}, {241, 181}, {1366, 768}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        PeReCanvas c;
        const int w = sizes[i][0], h = sizes[i][1];
        CHECK(pe_re_canvas_open(&c, w, h) && c.w >= 960 && c.h >= 720 && c.w == 960 + 2 * c.x0 && c.h == 720 + 2 * c.y0);
        memset(c.rgb, 200, (size_t)c.w * (size_t)c.h * 3);
        for (int k = 0; k < 12; k++) pe_re_canvas_put(&c, k % 4 * 240, k / 4 * 240, 240, 31, 0x80, 0);   /* the screen red, what is beside it left */
        uint8_t *out = calloc((size_t)w * (size_t)h, 4);
        CHECK(pe_re_canvas_show(&c, out, w, h));
        const double s = w / 320.0 < h / 240.0 ? w / 320.0 : h / 240.0;
        int red = 0, other = 0;
        for (int p = 0; p < w * h; p++) {
            const uint8_t *q = out + 4 * p;
            red += q[0] == 255 && !q[1], other += q[0] != 200 && !(q[0] == 255 && !q[1]);
        }
        CHECK(abs(red - (int)(320 * s * 240 * s)) <= 4 * (w + h) && other <= 4 * (w + h));   /* in place, blended only at its edge */
        free(out);
        pe_re_canvas_close(&c);
    }
    PeReCanvas c;
    CHECK(!pe_re_canvas_open(&c, 0, 100) && !pe_re_canvas_open(&c, 100000, 10));
    PeReTexture t;
    CHECK(!pe_re_texture(&t, NULL, 0, 0));
    CHECK(pe_re_canvas_open(&c, 320, 240));
    pe_re_canvas_put(&c, 5, 5, 1, 0x801F, 0x80, 1);                      /* half red over black; without its bit, or not asked: whole */
    pe_re_canvas_put(&c, 6, 5, 1, 0x001F, 0x80, 1), pe_re_canvas_put(&c, 7, 5, 1, 0x801F, 0x80, 0), pe_re_canvas_put(&c, 8, 5, 1, 0x001F, 0x40, 0);
    const uint8_t *q = c.rgb + 3 * (5 * c.w + 5);
    CHECK(q[0] == 127 && q[3] == 255 && q[6] == 255 && q[9] == 127);
    pe_re_canvas_put(&c, -2, -2, 3, 0x1F, 0x80, 0), pe_re_canvas_put(&c, 959, 719, 3, 0x1F, 0x80, 0);
    CHECK(c.rgb[0] == 255);
    pe_re_canvas_close(&c);
}

/* RE2's blink_timer0 and blink_sw0, stepped as its source does, against the skin's. */
static void test_blink(void) {
    static PeReUiFrame f;
    memset(&f, 0, sizeof f);
    f.skin = pe_re_game_pack("re2")->skin;
    CHECK(!pe_re_ui_look(&f, 500));
    for (int file = 0; file < 2; file++) {
        int timer = 2, sw = 0;
        f.map.on = f.map.arrow = !file, f.doc.on = (uint8_t)file;
        for (unsigned step = 0; step < 5000; step++) {
            const unsigned want = file ? (unsigned)sw << 8 : (unsigned)sw << 8 | (unsigned)timer;
            if (pe_re_ui_look(&f, step) != want) { CHECK(!"blink"); break; }
            if (sw) { if (timer < 10) sw = 0; timer -= 2; }
            else { if (file ? timer >= 0x33 : timer > 0x50) sw = 1; timer += 2; }
        }
    }
}

static void test_disc_window(const char *store, const PeReItemRules *rules) {
    static PeReSession s;
    static PeReUiFrame f;
    static PeReDocs docs;
    PeReInvState inv;
    PeReMenu m;
    PeReMenuEvent ev;
    PeSurface pic = {0};
    PeRePics icons = {0}, art = {0}, sheets[PE_RE_SKIN_SHEETS] = {0};
    PeReMapArt map = {0};
    const PeReUiDraw d = {.store = store, .icons = &icons, .docs = &art, .map = &map, .sheets = sheets};
    char name[40];
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2"), s.store = store;
    CHECK(!pe_imp_catalog_itemtable(store, "re2:items/all", &s.items, NULL, 0) && pe_re_session_exe_tables(&s));
    CHECK(pe_re_docs_read(&docs, store, "re2") == 25);
    const PeReMenuHostInfo host = {.map_pictures = 1, .docs = &docs, .map_keys = 1, .items_left = 1, .host_name = "Parasite Eve", .has_native_menu = 1};
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);

    /* all 20 map pages, each with everything on it: nothing the legend or the prompts would cover */
    memset(s.progress.flags.bits[PE_RE_FG_MAP], 0xFF, 32), memset(s.progress.flags.bits[PE_RE_FG_MAP_OPENED], 0xFF, 4);
    for (unsigned p = 0; p < PE_RE_MAP_PAGES; p++) pe_re_flag_set(&s.progress.flags, 33, p, 1);
    for (int p = 0; p < PE_RE_MAP_PAGES; p++) {
        pe_re_menu_open_status(&m, 1);
        m.stack[0].map_page = (uint8_t)(p + 1);
        pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        CHECK(f.map.on && f.map.page == p);
        for (int i = 0; i < f.map.count; i++)
            if (f.map.piece[i].y < 14 || f.map.piece[i].y + f.map.piece[i].h > 232)
                printf("map page %d: a piece at y %d to %d\n", p, f.map.piece[i].y, f.map.piece[i].y + f.map.piece[i].h);
        snprintf(name, sizeof name, "whole-map-%02d", p);
        whole(&pic, &f, &d, 960, 720, 0x102, name);
    }
    /* a floor half explored with every key named, in windows of every shape */
    memset(&s.progress, 0, sizeof s.progress);
    s.stage = 1, s.room = 0, s.facing = pe_re_facing_of(0xC00), s.floor = 1;
    const uint8_t been[] = {0, 1, 5, 6, 10, 12, 15};
    for (size_t i = 0; i < sizeof been; i++) pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP, (unsigned)pe_re2_map_bit(1, been[i]), 1);
    pe_re_flag_set(&s.progress.flags, 33, 2, 1), pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 3, 1), pe_re_flag_set(&s.progress.flags, PE_RE_FG_MAP_OPENED, 5, 1);
    static const uint8_t needs[][2] = {{4, 0x5B}, {5, 0x59}, {8, 0x5A}, {12, 0x5C}, {13, 0x5A}, {19, 0x5C}};
    for (size_t i = 0; i < sizeof needs / sizeof *needs; i++) pe_re_map_learn_key(&s, needs[i][0] | 0x80, needs[i][1]);
    pe_re_menu_open_status(&m, 1);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(f.map_keys == 6 && f.map.up && f.map.down && f.map.arrow);
    static const int sizes[][2] = {{320, 240}, {640, 480}, {1920, 1080}, {3440, 1440}, {600, 800}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        snprintf(name, sizeof name, "whole-hall-%dx%d", sizes[i][0], sizes[i][1]);
        whole(&pic, &f, &d, sizes[i][0], sizes[i][1], pe_re_ui_look(&f, 100), name);
    }
    for (int i = 0; i < 2; i++) {                                        /* it blinks: this has to be quick */
        const int w = i ? 3840 : 1920, h = i ? 2160 : 1080;
        const Uint64 from = SDL_GetTicksNS();
        CHECK(pe_ui_surface_begin(&pic, w, h));
        for (int k = 0; k < 10; k++) CHECK(pe_re_ui_draw_window(&pic, &f, w, h, (unsigned)k, &d));
        printf("the map at %d x %d: %.1f ms each\n", w, h, (double)(SDL_GetTicksNS() - from) / 1e7);
    }
    CHECK(pe_re_menu_confirm_in_frame(&m, &f));
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    whole(&pic, &f, &d, 960, 720, 0, "whole-rooms");

    /* all 25 files, every page */
    int pages = 0;
    for (int i = 0; i < docs.count; i++) {
        s.progress.held = 1, s.progress.pocket[0] = (PeReHeld){docs.doc[i].item, 1};
        pe_re_menu_open_status(&m, 2);
        pe_re_menu_select(&m, &inv, &s, rules, &host, 0, &ev);
        pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        CHECK(f.doc.on && f.doc.item == docs.doc[i].item);
        const int readable = f.doc.pages;
        for (int p = 0; p < readable; p++, pages++) {
            CHECK(f.doc.page == p);
            snprintf(name, sizeof name, "whole-file-%02d-%d", i, p);
            whole(&pic, &f, &d, 640, 480, p & 1 ? 0x100 : 0, p < 2 || p == readable - 1 ? name : NULL);
            pe_re_menu_pane_in_frame(&m, &f, 1);
            pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        }
    }
    CHECK(pages >= 2 * docs.count);
    /* a story pack's page there: short, as long as one can be, and with a letter RE2 hasn't */
    f.doc.written = 1;
    snprintf(f.doc.words, sizeof f.doc.words, "To whoever finds this:\n\nThe key is under the 3rd desk (left side).\nDon't trust the chief.\n\n- Barry");
    whole(&pic, &f, &d, 960, 720, 0, "whole-note-short");
    for (size_t i = 0; i + 1 < sizeof f.doc.words; i++) f.doc.words[i] = i % 7 == 6 ? ' ' : 'w';
    f.doc.words[sizeof f.doc.words - 1] = 0;
    whole(&pic, &f, &d, 960, 720, 0, "whole-note-long");
    snprintf(f.doc.words, sizeof f.doc.words, "Caf\xC3\xA9");
    CHECK(!pe_re_ui_window(&f, &d));

    /* the lists, in the files tab all 25 in the box */
    for (int i = 0; i < 25; i++) s.progress.box[i] = (PeReHeld){docs.doc[i].item, 1};
    s.progress.boxed = 25, s.progress.held = 0;
    for (int at = 0; at < 6; at++) {
        static const char *const names[] = {"files", "files-end", "system", "paused", "help", "none"};
        if (at == 5) s.progress.boxed = 0;
        if (at == 3 || at == 4) pe_re_menu_open_pause(&m);
        else pe_re_menu_open_status(&m, at == 2 ? 3 : 2);
        if (at == 1) m.stack[0].cursor = 24;
        if (at == 4) pe_re_menu_select(&m, &inv, &s, rules, &host, 4, &ev);
        pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        CHECK(f.screen != PE_RE_SCREEN_HELP || at == 4);
        snprintf(name, sizeof name, "whole-%s", names[at]);
        whole(&pic, &f, &d, at == 3 ? 1280 : 960, 720, 0, name);
    }
    pe_re_menu_open_status(&m, 0);                                       /* the inventory keeps its panel */
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(!pe_re_ui_window(&f, &d));

    /* any of the art missing: that screen's panel */
    PeRePics none[PE_RE_SKIN_SHEETS] = {0};
    PeReUiDraw bare = {.store = "no-such-store", .icons = &icons, .docs = &art, .map = &map, .sheets = none};
    pe_re_menu_open_pause(&m);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    CHECK(!pe_re_ui_window(&f, &bare) && pe_re_ui_window(&f, &d));
    size_t held = 0;
    for (int open = 0; open < 50; open++) {                              /* opened and closed: nothing piles up */
        for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&sheets[i]);
        if (open == 1) held = HELD();
        CHECK(open < 2 || HELD() == held);
        whole(&pic, &f, &d, 320, 240, 0, NULL);
    }
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&sheets[i]), pe_re_pics_clear(&none[i]);
    pe_re_pics_clear(&art), pe_re_pics_clear(&icons), pe_re_map_art_clear(&map);
    pe_ui_surface_free(&pic);
    free(s.items);
    printf("ok: 20 map pages, 25 files (%d pages) and the lists over the whole window\n", pages);
}

/* The item box over the whole window: with a lot carried and stored, on both sides, and with nothing at all */
/* Looking at an item: the words, and the name it has until then */
static void test_check(void) {
    static PeReSession s;
    static const PeReGame game = {.game = "re2"};
    char text[4096], out[PE_RE_TOLD_MAX];
    size_t n = 0;
    for (int i = 0; i < 2 * PE_IMP_ITEM_WORDS; i++)
        n += (size_t)snprintf(text + n, sizeof text - n, i == 5 ? "\n " : i == 0x59 ? "One\nline.#Two" : i < PE_IMP_ITEM_WORDS ? "W%d" : "N%d", i) + 1;
    PeImpLogicBuilder *b = pe_imp_logic_begin(PE_IMP_RE2, 0, 0, 0);
    pe_imp_logic_add(b, PE_IMP_LOGIC_TEXT, 2 * PE_IMP_ITEM_WORDS, text, (uint32_t)n);
    s.game = &game;
    CHECK(pe_re_check_words(&s, 0x59, out, sizeof out) && pe_re_check_name(&s, 0x59, out, sizeof out));   /* an older scan */
    s.item_words = pe_imp_logic_finish(b);
    CHECK(!pe_re_check_words(&s, 0x59, out, sizeof out) && !strcmp(out, "One\nline.\fTwo"));
    CHECK(pe_re_check_words(&s, 5, out, sizeof out) && pe_re_check_words(&s, 0, out, sizeof out) && pe_re_check_words(&s, 100, out, sizeof out));
    CHECK(!pe_re_check_name(&s, 0x59, out, sizeof out) && !strcmp(out, "N189"));
    CHECK(pe_re_check_name(&s, 0x26, out, sizeof out));                /* a herb has the one name */
    pe_re_check_done(&s, 0x26), pe_re_check_done(&s, 0x59);
    CHECK(pe_re_check_name(&s, 0x59, out, sizeof out) && !pe_re_check_name(&s, 0x5A, out, sizeof out));
    CHECK(!pe_re_flag(&s.progress.flags, PE_RE_FG_CHECKED, 1));       /* not in the bits scripts have there */
    /* kept in the save */
    static uint8_t bytes[PE_RE_SAVE_SIZE];
    static PeReSaved back;
    const PeReGame *real = pe_re_game_named("re2");
    if (real) {
        s.game = real, pe_re_save_encode(&s, 1, bytes);
        CHECK(!pe_re_save_decode(bytes, &back) && pe_re_flag(&back.progress.flags, PE_RE_FG_CHECKED, PE_RE_CHECKED_AT + 1));
    }
    free(s.item_words);
    memset(&s, 0, sizeof s);
}

/* The disc's: something is said of every item, in letters there are, and each has its picture */
static void test_disc_look(const char *store, const PeReItemRules *rules) {
    static PeReSession s;
    static PeRePics sheets[PE_RE_SKIN_SHEETS];
    static const PeReGame game = {.game = "re2"};
    const PeReSkinWindow *own = pe_re_skin_re2.window;
    const PeReSkinArt with = {.store = store, .sheets = sheets};
    char told[PE_RE_TOLD_MAX], paged[PE_RE_TOLD_MAX], name[48];
    int said = 0, renamed = 0;
    s.game = &game;
    CHECK(!pe_imp_catalog_roomlogic(store, "re2:" PE_IMP_ITEM_WORDS_ID, &s.item_words, NULL, 0) && s.item_words);
    if (!s.item_words) return;
    for (uint16_t i = 1; i < PE_IMP_ITEM_WORDS; i++) {
        if (pe_re_check_words(&s, i, told, sizeof told)) { printf("nothing is said of item %02X\n", i); continue; }
        said++;
        CHECK(own->pages(told, &with, paged, sizeof paged));
        if (rules->checked_flag(i)) { CHECK(!pe_re_check_name(&s, i, name, sizeof name) && strlen(name) > 3); renamed++; }
        if (i != 0x01 && i != 0x31 && i != 0x59 && i != 0x26) continue;
        for (int k = 0; k < 3; k++) {
            static const int size[3][2] = {{1920, 1080}, {960, 720}, {600, 900}};
            const int w = size[k][0], h = size[k][1], bottom = h * 3 / 4;
            PeSurface pic = {0};
            char out[40];
            CHECK(pe_ui_surface_begin(&pic, w, h) && own->look_at(i, i == 0x59 ? "Name" : "Item", &with, pic.pixels, w, h, bottom));
            CHECK(!pic.pixels[((size_t)bottom * (size_t)w + 5) * 4 + 3] && pic.pixels[(5 * (size_t)w + 5) * 4 + 3] > 180);
            snprintf(out, sizeof out, "look-%02x-%d", i, k), keep(&pic, out);
            pe_ui_surface_free(&pic);
        }
    }
    CHECK(said >= 95 && renamed == 9);
    printf("ok: something is said of %d items, %d are renamed by it\n", said, renamed);
    PeSurface pic = {0};
    CHECK(pe_ui_surface_begin(&pic, 600, 480) && !own->look_at(0x7000, "Item", &with, pic.pixels, 600, 480, 300));   /* no such picture */
    pe_ui_surface_free(&pic);
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&sheets[i]);
    free(s.item_words);
    memset(&s, 0, sizeof s);
}

static void test_disc_box(const char *store, const PeReItemRules *rules) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeSurface pic = {0};
    PeRePics icons = {0}, sheets[PE_RE_SKIN_SHEETS] = {0};
    const PeReUiDraw d = {.store = store, .icons = &icons, .sheets = sheets};
    memset(&s, 0, sizeof s);
    s.game = pe_re_game_named("re2"), s.store = store;
    CHECK(!pe_imp_catalog_itemtable(store, "re2:items/all", &s.items, NULL, 0));
    const PeReSkin *skin = pe_re_game_pack("re2")->skin;
    CHECK(skin->window->box(store, NULL) && !skin->window->box("no-such-store", NULL) && !skin->window->box(NULL, NULL));
    const PeReMenuRound ammo[] = {{.item = 0x14, .count = 118}, {.item = 0x15, .count = 7}};
    const PeReMenuHostInfo host = {.box_grid = 1, .ammo = ammo, .ammo_count = 2};
    static const uint16_t carried[] = {0x26, 0x12, 0x1E, 0x23, 0x59, 0x31}, stored[] = {0x07, 0x15, 0x0F, 0x5A, 0x28, 0x11, 0x17};
    for (int i = 0; i < 6; i++) s.progress.pocket[i] = (PeReHeld){carried[i], (uint16_t)(i == 2 ? 3 : 1)};
    for (int i = 0; i < 7; i++) s.progress.box[i] = (PeReHeld){stored[i], (uint16_t)(i == 1 ? 14 : 1)};
    s.progress.held = 6, s.progress.boxed = 7;
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    static const struct { const char *name; int w, h, pane, down; } k_view[] = {
        {"box-carried", 1280, 960, 0, 0}, {"box-carried-wide", 1920, 1080, 0, 3}, {"box-stored", 1280, 960, 1, 2},
        {"box-stored-first", 640, 480, 1, 0}, {"box-stored-tiny", 320, 240, 1, 6}, {"box-tall", 600, 800, 1, 1}};
    for (size_t v = 0; v < sizeof k_view / sizeof *k_view; v++) {
        pe_re_menu_open_item_box(&m);
        pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        CHECK(f.box_grid && f.row_count == 15);
        if (k_view[v].pane) pe_re_menu_pane_in_frame(&m, &f, 0), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        for (int i = 0; i < k_view[v].down; i++) pe_re_menu_move_in_frame(&m, &f, 1), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        CHECK(f.active_pane == k_view[v].pane && f.rows[f.cursor].pane == k_view[v].pane);
        whole(&pic, &f, &d, k_view[v].w, k_view[v].h, pe_re_ui_look(&f, 20), k_view[v].name);
    }
    for (unsigned beat = 0; beat < 500; beat++) {                        /* what blinks stays between the game's bounds */
        f.active_pane = 0;
        const unsigned tint = pe_re_ui_look(&f, beat);
        f.active_pane = 1;
        CHECK(tint >= 44 && tint <= 125 && pe_re_ui_look(&f, beat) <= 63);
    }
    for (int i = 0; i < 7; i++) s.progress.box[i].item = (uint16_t)(i < 5 ? 9 + i : i);   /* the longest names; box_info has them whole */
    pe_re_menu_open_item_box(&m), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    pe_re_menu_pane_in_frame(&m, &f, 0), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    for (int i = 0; i < 2; i++) pe_re_menu_move_in_frame(&m, &f, 1), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    whole(&pic, &f, &d, 1280, 960, 30, "box-long-names");
    snprintf(f.rows[f.cursor].label, sizeof f.rows[0].label, "Lance-grenades M79 a grenades incendiaires");
    whole(&pic, &f, &d, 1280, 960, 30, "box-translated");
    for (int i = 0; i < 24; i++) s.progress.pocket[i] = (PeReHeld){(uint16_t)(i == 5 ? 0x11 : 0x26 + i % 9), 1};    /* a bag of 24: it scrolls */
    s.progress.held = 24;
    pe_re_menu_open_item_box(&m), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    for (int v = 0; v < 3; v++) {
        static const char *const k_part[] = {"box-bag-top", "box-bag-middle", "box-bag-end"};
        whole(&pic, &f, &d, 1280, 960, 120, k_part[v]);
        for (int i = 0; i < 6 + v * 20; i++) pe_re_menu_move_in_frame(&m, &f, 1), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
        CHECK(!f.active_pane && !f.rows[f.cursor].pane);
    }
    f.active_pane = 0;
    CHECK(pe_re_ui_look(&f, 0) == 50 && pe_re_ui_look(&f, 25) == 125 && pe_re_ui_look(&f, 26) == 122);
    snprintf(f.rows[0].label, sizeof f.rows[0].label, "Caf\xC3\xA9 of a very long name that goes on x9");   /* letters RE2 hasn't */
    whole(&pic, &f, &d, 640, 480, 50, "box-odd-name");
    CHECK(skin->window->box(store, &f));                                 /* an accent goes; Japanese has no letters there: the panel */
    snprintf(f.rows[0].label, sizeof f.rows[0].label, "\xE3\x83\x8F\xE3\x83\xBC\xE3\x83\x96");
    CHECK(!skin->window->box(store, &f));
    whole(&pic, &f, &d, 640, 480, 50, "box-no-letters");
    for (int i = 0; i < 2; i++) {                                        /* it blinks: this has to be quick */
        const int w = i ? 3840 : 1920, h = i ? 2160 : 1080;
        const Uint64 from = SDL_GetTicksNS();
        CHECK(pe_ui_surface_begin(&pic, w, h));
        for (int k = 0; k < 10; k++) CHECK(pe_re_ui_draw_window(&pic, &f, w, h, (unsigned)(44 + 3 * k), &d));
        printf("the item box at %d x %d: %.1f ms each\n", w, h, (double)(SDL_GetTicksNS() - from) / 1e7);
    }
    /* a full box and more carried than the grid shows, then nothing on either side */
    for (int i = 0; i < 64; i++) s.progress.box[i] = (PeReHeld){(uint16_t)(1 + i), 1};
    s.progress.boxed = 64;
    for (int i = 0; i < 8; i++) s.progress.pocket[i] = (PeReHeld){(uint16_t)(0x0F + i % 4), 1};
    s.progress.held = 8;
    pe_re_menu_open_item_box(&m);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    for (int i = 0; i < 6; i++) pe_re_menu_move_in_frame(&m, &f, 1), pe_re_menu_build_frame(&m, &inv, &s, rules, &host, &f);
    whole(&pic, &f, &d, 1280, 960, 100, "box-full-screen");
    s.progress.boxed = s.progress.held = 0;
    const PeReMenuHostInfo nothing = {.box_grid = 1};
    pe_re_menu_open_item_box(&m);
    pe_re_menu_build_frame(&m, &inv, &s, rules, &nothing, &f);
    whole(&pic, &f, &d, 1280, 960, 100, "box-nothing");
    /* the same grid where an item is asked for: a few things, a crowd of them, one alone and one with no picture */
    static const struct { const char *name; int w, h, held, down; } k_use[] = {
        {"use-few", 1280, 960, 5, 0}, {"use-two-slot", 1920, 1080, 5, 2}, {"use-one", 640, 480, 1, 0},
        {"use-many", 1280, 960, 24, 9}, {"use-tiny", 320, 240, 24, 11}, {"use-tall", 600, 800, 5, 1}};
    for (size_t v = 0; v < sizeof k_use / sizeof *k_use; v++) {
        static const uint16_t few[] = {0x26, 0x59, 0x1E, 0x12, 0x33};
        for (int i = 0; i < k_use[v].held; i++) s.progress.pocket[i] = (PeReHeld){(uint16_t)(k_use[v].held < 6 ? few[i] : 0x1E + i), (uint16_t)(i == 2 ? 3 : 1)};
        s.progress.held = k_use[v].held;
        pe_re_menu_open_key_picker(&m), pe_re_menu_build_frame(&m, &inv, &s, rules, &nothing, &f);
        CHECK(f.box_grid && f.row_count == k_use[v].held && skin->window->box(store, &f));
        for (int i = 0; i < k_use[v].down; i++) pe_re_menu_move_in_frame(&m, &f, 1), pe_re_menu_build_frame(&m, &inv, &s, rules, &nothing, &f);
        whole(&pic, &f, &d, k_use[v].w, k_use[v].h, pe_re_ui_look(&f, 20), k_use[v].name);
    }
    snprintf(f.rows[f.cursor].label, sizeof f.rows[0].label, "Lance-grenades M79 a grenades incendiaires"), f.rows[f.cursor].item = 0xFE;
    whole(&pic, &f, &d, 1280, 960, 100, "use-translated");
    /* questions: over the room, else on a page of their own */
    static const char *const yes[] = {"Yes", "No"}, *const six[] = {"1", "2", "3", "4", "5", "6"}, *const gas[] = {"Fight directly", "Release the gas canister"};
    static const char *const start[] = {"New Game: Leon A", "New Game: Claire A", "New Game: Leon B", "New Game: Claire B", "Continue current save",
                                        "Continue from last room", "Load saved game", "Back", "New Game: Extreme Battle"};
    static const char *board[38], *lots[80];
    static char keycap[36][2], lot[80][24], longest[PE_RE_QUESTION_MAX];
    for (int i = 0; i < 36; i++) keycap[i][0] = (char)(i < 26 ? 'A' + i : '0' + i - 26), board[i] = keycap[i];
    board[36] = "Delete", board[37] = "Enter";
    for (int i = 0; i < 80; i++) snprintf(lot[i], sizeof lot[i], "Answer number %d", i + 1), lots[i] = lot[i];
    for (size_t i = 0; i + 1 < sizeof longest; i++) longest[i] = i % 7 == 6 ? ' ' : 'w';
    static const char *const odd[] = {"Oui", "Non\xC3\xA9"};
    const struct { const char *name, *text; const char *const *label; int count, at, over; } k_ask[] = {
        {"ask-yes", "Will you take the Spade Key?", yes, 2, 0, 1}, {"ask-two-lines", "You no longer need the Spade Key.\nWill you discard it?", yes, 2, 1, 1},
        {"ask-six", "Which one will you press?", six, 6, 3, 1}, {"ask-gas", "The Alligator is coming.", gas, 2, 1, 1},
        {"ask-none", "", yes, 2, 0, 1}, {"ask-start", "Resident Evil 2", start, 9, 1, 0}, {"ask-board", "The computer asks for a password.\n> NED", board, 38, 13, 0},
        {"ask-board-end", "Password\n> NED", board, 38, 36, 0}, {"ask-many", "Which one?", lots, 80, 40, 0}, {"ask-long", longest, yes, 2, 0, -1}};
    static const int k_window[][2] = {{1280, 960}, {1920, 1080}, {640, 480}, {320, 240}, {600, 900}};
    for (size_t i = 0; i < sizeof k_ask / sizeof *k_ask; i++)
        for (size_t v = 0; v < sizeof k_window / sizeof *k_window; v++) {
            const int w = k_window[v][0], h = k_window[v][1];
            PeReChoice ask;
            int clear = 0, veil = 0, bright = 0, wrong = 0;
            CHECK(pe_re_choice_open(&ask, k_ask[i].text, k_ask[i].label, k_ask[i].count, k_ask[i].at));
            pe_re_choice_frame(&ask, skin, &f);
            CHECK(pe_re_ui_window(&f, &d) && pe_ui_surface_begin(&pic, w, h) && pe_re_ui_draw_window(&pic, &f, w, h, 1, &d));
            for (int p = 0; p < w * h; p++) {
                const uint8_t *q = pic.pixels + 4 * p;
                clear += !q[3], veil += q[3] > 0 && q[3] < 200, bright += q[3] == 255 && q[0] > 120;
                wrong += q[0] > q[3] || q[1] > q[3] || q[2] > q[3];                         /* premultiplied */
            }
            CHECK(!wrong && bright > 0);
            if (k_ask[i].over > 0) CHECK(clear > w * h / 2 && veil > w * h / 10);
            if (!k_ask[i].over) CHECK(!clear && !veil);
            char name[48];
            snprintf(name, sizeof name, "%s-%d", k_ask[i].name, w);
            keep(&pic, name);
        }
    CHECK(pe_re_ui_look(&f, 0) == 1 && pe_re_ui_look(&f, 23) == 1 && !pe_re_ui_look(&f, 24) && !pe_re_ui_look(&f, 31) && pe_re_ui_look(&f, 32) == 1);
    {
        PeReChoice ask;
        pe_re_choice_open(&ask, "Le prendre ?", odd, 2, 0), pe_re_choice_frame(&ask, skin, &f);
        CHECK(!pe_re_ui_window(&f, &d));                                  /* no letter for it: the panel */
        pe_re_choice_open(&ask, "Take it?", yes, 2, 0), pe_re_choice_frame(&ask, NULL, &f);
        CHECK(!pe_re_ui_window(&f, &d));                                  /* Menu style Plain */
        static const char *const notes[] = {"[X] Open  Item Box", "Items left in this room", "[X] Take  Shotgun Parts (stock & barrel)"};
        const PeReSkinArt with = {.store = store, .sheets = sheets};
        for (int i = 0; i < 3; i++) {
            int w = 0, h = 0;
            uint8_t *strip = skin->window->note(notes[i], &with, &w, &h);
            CHECK(strip && w > 100 && w < 420 && h == 36 && pe_ui_surface_begin(&pic, w, h));
            if (strip) memcpy(pic.pixels, strip, (size_t)w * (size_t)h * 4);
            char name[16];
            snprintf(name, sizeof name, "note-%d", i);
            keep(&pic, name), free(strip);
        }
        int w = 0, h = 0;
        CHECK(!skin->window->note("Ouvrir \xC3\xA9", &with, &w, &h));
        test_words(skin->window, &with);
    }
    PeRePics none[PE_RE_SKIN_SHEETS] = {0};                              /* art missing: the panel */
    const PeReUiDraw bare = {.store = "no-such-store", .icons = &icons, .sheets = none};
    CHECK(!pe_re_ui_window(&f, &bare));
    for (int i = 0; i < PE_RE_SKIN_SHEETS; i++) pe_re_pics_clear(&sheets[i]), pe_re_pics_clear(&none[i]);
    pe_re_pics_clear(&icons);
    pe_ui_surface_free(&pic);
    free(s.items);
    puts("ok: the item box over the whole window");
}

static void test_disc(const char *disc, const char *pre_store) {
    static PeReSession s;
    static PeReUiFrame f;
    PeImpScan sc;
    PeReInvState inv;
    PeReMenu m;
    PeSurface pic = {0};
    PeRePics icons = {0};
    const char *const store = (pre_store && *pre_store) ? pre_store : "pe-re-ui-draw-test";
    const PeReItemRules *rules = pe_re_item_rules("re2");
    /* a store scanned before still reads its pictures off the disc by these */
    CHECK(!pe_imp_add_reader(&g_re2_items_ps1) && !pe_imp_add_reader(&g_re2_item_icons_ps1) &&
          !pe_imp_add_reader(&g_re2_maps_ps1) && !pe_imp_add_reader(&g_re2_files_ps1) && !pe_imp_add_reader(&g_re2_exe_tables_ps1) &&
          !pe_imp_add_reader(&g_re2_core_palette_ps1) && !pe_imp_add_reader(&g_re2_status_ps1) && !pe_imp_add_reader(&g_re2_status_extra_ps1) &&
          !pe_imp_add_reader(&g_re2_box_screen_ps1) && !pe_imp_add_reader(&g_re2_item_pictures_ps1));
    if (!pre_store || !*pre_store) CHECK(!pe_imp_scan(store, disc, NULL, &sc));
    pocket(&s, (const uint16_t[]){2, 0x0F, 0x14, 0x26, 0x23, 0x35, 0x59}, 7);
    s.progress.pocket[2].count = 30;
    CHECK(!pe_imp_catalog_itemtable(store, "re2:items/all", &s.items, NULL, 0));
    for (int i = 0; i < 6; i++) s.progress.box[i].item = (uint16_t)(7 + 9 * i), s.progress.box[i].count = 1;
    s.progress.boxed = 6;
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    PeReUiDraw d = {.store = store, .icons = &icons, .life = 45, .life_max = 60};
    for (int box = 0; box < 2; box++)
        for (int small = 0; small < 2; small++) {
            const float sc_ = small ? 0.62f : 1.5f;
            char name[40];
            if (box) pe_re_menu_open_item_box(&m); else pe_re_menu_open_status(&m, 0);
            pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
            float wide, high;
            pe_re_ui_canvas(&f, &wide, &high);
            const int w = (int)(wide * sc_), h = (int)(high * sc_);
            CHECK(pe_ui_surface_begin(&pic, w, h));
            pe_re_ui_draw(&pic, &f, w, h, sc_, &d);
            snprintf(name, sizeof name, "%s-%s", box ? "box" : "status", small ? "small" : "large");
            keep(&pic, name);
            if (!box) continue;                              /* and with the box's side chosen, her pockets full */
            pe_re_menu_pane_in_frame(&m, &f, 1);
            pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
            CHECK(f.active_pane == 1 && !f.rows[f.cursor].enabled && f.description[0]);
            CHECK(pe_ui_surface_begin(&pic, w, h));
            pe_re_ui_draw(&pic, &f, w, h, sc_, &d);
            snprintf(name, sizeof name, "box-full-%s", small ? "small" : "large");
            keep(&pic, name);
        }
    unsigned w = 0, h = 0;
    for (int i = 1; i < 0x64; i++) CHECK(pe_re_pics_get(&icons, store, "re2:items/icons", i, &w, &h) && w == 40 && h == 30);
    printf("ok: every item icon of the disc decodes, 40 x 30\n");
    size_t held = 0;
    for (int open = 0; open < 50; open++) {                              /* opened and closed: nothing piles up */
        pe_re_pics_clear(&icons);
        if (open == 1) held = HELD(), printf("menu closed: %zu bytes held\n", held);
        CHECK(open < 2 || HELD() == held);
        CHECK(pe_ui_surface_begin(&pic, 990, 645));
        pe_re_ui_draw(&pic, &f, 990, 645, 1.5f, &d);
        CHECK(icons.record && icons.pic[2].rgba);
    }
    pe_re_pics_clear(&icons);
    pe_ui_surface_free(&pic);
    free(s.items);
    test_disc_status(store);
    test_disc_maps(store, rules);
    test_disc_docs(store, rules);
    test_disc_window(store, rules);
    test_disc_box(store, rules);
    test_disc_look(store, rules);
}

/* A voice line's subtitle: one line when it fits, wrapped when it doesn't, never wider than the window. */
static void test_caption(void) {
    static PeSurface s;
    const char *longer = "Barry: S.T.A.R.S. tried to warn them about Umbrella, and nobody listened. Now the whole city is paying for it.";
    CHECK(pe_re_ui_draw_caption(&s, "Barry: Hold it!", 960, 1.0f) && s.w < 300 && s.h < 50 && s.pixels);
    const int one = s.h;
    keep(&s, "caption_short");
    CHECK(pe_re_ui_draw_caption(&s, longer, 960, 1.0f) && s.w <= 960 && s.h > one && s.h < 3 * one);
    keep(&s, "caption_long");
    CHECK(pe_re_ui_draw_caption(&s, longer, 320, 0.44f) && s.w <= 320);
    keep(&s, "caption_small");
    char word[190];
    memset(word, 'W', sizeof word - 1), word[sizeof word - 1] = 0;      /* one endless word: cut off, not looped on */
    CHECK(pe_re_ui_draw_caption(&s, word, 320, 1.0f) && s.w <= 320);
    CHECK(!pe_re_ui_draw_caption(&s, "", 320, 1.0f) && !pe_re_ui_draw_caption(&s, NULL, 320, 1.0f));
    pe_ui_surface_free(&s);
}

/* Whom to fight: inside the window at any size, with few enemies and with a room full, and the one she is at shown */
static void test_pick_cards(void) {
    static PeSurface s;
    static PeRePickView v, moved;
    static const int win[][2] = {{320, 240}, {640, 480}, {1280, 960}, {1920, 1080}, {3440, 1440}, {900, 1200}};
    static const char *const name[] = {"Zombie", "Licker", "Evolved Licker", "WWWWWWWWWWWWWWWWWWWWWWW"};
    for (int i = 0; i < 6; i++)
        for (int n = 1; n <= PE_RE_ENEMIES_MAX; n += n == 1 ? 2 : n == 3 ? 4 : 9) {
            memset(&v, 0, sizeof v);
            v.count = n, v.most = 7, v.at = n / 2, v.full = n > 7, v.chosen = n > 7 ? 7 : n > 1 ? n - 1 : 0;
            for (int k = 0; k < n; k++) {
                snprintf(v.card[k].name, sizeof v.card[k].name, "%s", name[n == 7 ? 3 : k % 3]);
                v.card[k].on = n > 1 && k < v.chosen, v.card[k].nearest = k == n / 2;
            }
            CHECK(pe_re_ui_draw_pick(&s, &v, NULL, win[i][0], win[i][1]) && s.w <= win[i][0] && s.h < win[i][1] / 3);
            char f[40];
            snprintf(f, sizeof f, "pick_%d_%d", win[i][0], n), keep(&s, f);
            const size_t size = (size_t)s.w * (size_t)s.h * 4;
            uint8_t *was = malloc(size);
            memcpy(was, s.pixels, size), moved = v;
            for (int at = 0; at < n && !(i % 2); at++) {                 /* each place looks its own: the cursor is never out of sight */
                if (at == v.at) continue;
                moved.at = at;
                CHECK(pe_re_ui_draw_pick(&s, &moved, NULL, win[i][0], win[i][1]) && memcmp(was, s.pixels, size));
            }
            free(was);
        }
    for (int n = 6; n <= 10; n++) {                                      /* crowds as the rooms have them */
        memset(&v, 0, sizeof v);
        v.count = n, v.most = 7, v.at = n - 2, v.full = n > 7, v.chosen = n > 7 ? 7 : n;
        for (int k = 0; k < n; k++) snprintf(v.card[k].name, sizeof v.card[k].name, "Zombie"), v.card[k].on = k < v.chosen, v.card[k].nearest = k == 2;
        CHECK(pe_re_ui_draw_pick(&s, &v, NULL, 1280, 960) && s.w <= 1280);
        char f[40];
        snprintf(f, sizeof f, "pick_crowd_%d", n), keep(&s, f);
    }
    v.adding = 1, v.most = 3, v.full = 0;                                 /* and over a fight that is on, in its own words */
    CHECK(pe_re_ui_draw_pick(&s, &v, NULL, 1280, 960));
    keep(&s, "pick_adding");
    v.full = 1;
    CHECK(pe_re_ui_draw_pick(&s, &v, NULL, 1280, 960));
    v.count = 0;
    CHECK(!pe_re_ui_draw_pick(&s, &v, NULL, 640, 480) && !pe_re_ui_draw_pick(&s, NULL, NULL, 640, 480));
    v.count = 1;
    CHECK(!pe_re_ui_draw_pick(&s, &v, NULL, 20, 20));
    pe_ui_surface_free(&s);
}

/* The picked item beside PE's own bag: clear of the list above it and of her health to its right, at any window size,
 * however long the name. */
static void test_item_note(void) {
    static PeSurface s;
    static uint8_t red[40 * 30 * 4];
    for (int i = 0; i < 40 * 30; i++) red[4 * i] = 255, red[4 * i + 3] = 255;
    const PeRePic pic = {red, 40, 30}, none = {0};
    static const int win[][2] = {{320, 240}, {640, 480}, {1280, 960}, {1920, 1080}, {3440, 1440}, {900, 1200}};
    static const char *const name[] = {"Herb G", "[MIX] Handgun Ammo with a long name x255", ""};
    for (int i = 0; i < 6; i++)
        for (int n = 0; n < 6; n++) {
            const int w = win[i][0], h = win[i][1];
            int nh = 0, up = 0, x0 = w, x1 = -1, reds = 0;
            CHECK(pe_re_ui_draw_item_note(&s, &pic, n > 2 ? &pic : NULL, name[n % 3], w, h, &nh, &up));
            CHECK(s.w <= w && nh > 0 && nh < s.h && up >= 0 && up + nh <= h);
            for (int y = 0; y < nh; y++)
                for (int x = 0; x < s.w; x++) {
                    const uint8_t *p = s.pixels + 4 * (y * s.w + x);
                    if (!p[3]) continue;
                    const int at = (w - s.w) / 2 + x;
                    if (at < x0) x0 = at;
                    if (at > x1) x1 = at;
                    reds += p[0] > 240 && p[1] < 10;
                }
            const double view = w * 3.0 < h * 4.0 ? w : h * 4.0 / 3.0, u = view / 320.0;
            const double left = (w - view) / 2, top = (h - 240 * u) / 2;
            CHECK(x0 >= left + 28 * u - 1 && x1 <= left + 219 * u + 1);
            CHECK(h - up - nh >= top + 196 * u - 1 && h - up <= top + 233 * u + 1);
            CHECK(reds > 0);
            if (!i || i == 2) { char f[40]; snprintf(f, sizeof f, "item_note_%d_%d", w, n); keep(&s, f); }
        }
    /* what two make: herbs, and a part with a long gun, inside the same place and with every picture there */
    static uint8_t shade[3][40 * 30 * 4];
    for (int k = 0; k < 3; k++) for (int i = 0; i < 40 * 30; i++) shade[k][4 * i + k] = 255, shade[k][4 * i + 3] = 255;
    for (int i = 0; i < 6; i++)
        for (int gun = 0; gun < 2; gun++) {
            const int w = win[i][0], h = win[i][1];
            int nh = 0, up = 0, seen[3] = {0}, x0 = w, x1 = -1;
            PeRePic pics[3][2] = {{{0}}};
            for (int k = 0; k < 3; k++) pics[k][0] = pics[k][1] = (PeRePic){shade[k], 40, 30};
            pics[0][1] = none;
            if (!gun) pics[1][1] = pics[2][1] = none;
            CHECK(pe_re_ui_draw_recipe_note(&s, (const PeRePic (*)[2])pics, w, h, &nh, &up) && up >= 0 && up + nh <= h);
            for (int y = 0; y < nh; y++)
                for (int x = 0; x < s.w; x++) {
                    const uint8_t *p = s.pixels + 4 * (y * s.w + x);
                    if (!p[3]) continue;
                    const int at = (w - s.w) / 2 + x;
                    x0 = at < x0 ? at : x0, x1 = at > x1 ? at : x1;
                    for (int k = 0; k < 3; k++) seen[k] += p[k] > 240 && p[(k + 1) % 3] < 10 && p[(k + 2) % 3] < 10;
                }
            const double view = w * 3.0 < h * 4.0 ? w : h * 4.0 / 3.0, u = view / 320.0, left = (w - view) / 2;
            CHECK(x0 >= left + 28 * u - 1 && x1 <= left + 219 * u + 1);
            CHECK(seen[0] > 0 && seen[1] > seen[0] * (gun ? 1.7 : .8) && seen[2] > seen[0] * (gun ? 1.7 : .8));
            if (i == 2) keep(&s, gun ? "recipe_gun" : "recipe_herb");
            pics[2][0] = none;
            CHECK(!pe_re_ui_draw_recipe_note(&s, (const PeRePic (*)[2])pics, w, h, &nh, &up));
        }
    int nh, up;
    CHECK(!pe_re_ui_draw_item_note(&s, &none, NULL, "Herb G", 1280, 960, &nh, &up));
    CHECK(!pe_re_ui_draw_item_note(&s, &pic, NULL, "Herb G", 20, 20, &nh, &up));
    pe_ui_surface_free(&s);
}

/* The item box is as wide as its longest name, the same on both sides, and a translation's longer ones stay inside. */
static void test_box_width(void) {
    static PeReUiFrame f;
    static PeSurface s;
    PeRePics icons = {0};
    static const char *const names[][3] = {{"Green Herb", "Ink Ribbon x3", "Hand Gun Bullets x18"},
        {"Herbe verte", "Ruban encreur x3", "Munitions de pistolet mitrailleur x18"},
        {"Green Herb", "Ink Ribbon x3", "Ein ganz und gar unwahrscheinlich langer Name x250"}};
    float w[3], h, swapped;
    for (int n = 0; n < 3; n++) {
        memset(&f, 0, sizeof f);
        f.screen = PE_RE_SCREEN_ITEM_BOX, f.slots_used = 7, f.slots_max = 8, f.box_used = 7, f.box_max = 64, f.row_count = 6;
        for (int i = 0; i < 6; i++) {
            f.rows[i] = (PeReUiRow){.item = (uint16_t)(1 + i), .pane = (uint8_t)(i / 3), .icon = {-1, -1}, .enabled = 1, .width = 1};
            snprintf(f.rows[i].label, sizeof f.rows[i].label, "%s", names[i < 3 ? n : 0][i % 3]);
        }
        snprintf(f.description, sizeof f.description, "Restores full HP and cures poison (field & battle).");
        pe_re_ui_canvas(&f, &w[n], &h);
        for (int i = 0; i < 6; i++) f.rows[i].pane ^= 1;                /* everything changes sides */
        pe_re_ui_canvas(&f, &swapped, &h);
        CHECK(swapped == w[n] && h == 430 && w[n] <= 660);
        for (int i = 0; i < 6; i++) f.rows[i].pane ^= 1;
        for (int small = 0; small < 2; small++) {
            const float sc = small ? 0.62f : 1.75f;
            const int pw = (int)(w[n] * sc), ph = (int)(h * sc);
            char name[40];
            CHECK(pe_ui_surface_begin(&s, pw, ph));
            pe_re_ui_draw(&s, &f, pw, ph, sc, &(PeReUiDraw){.icons = &icons});
            /* no letters between the columns */
            int bright = 0;
            for (int y = (int)(70 * sc); y < ph - (int)(70 * sc); y++)
                for (int x = pw / 2 - (int)(5 * sc); x < pw / 2 + (int)(5 * sc); x++) bright += s.pixels[4 * (y * s.w + x) + 1] > 120;
            CHECK(!bright);
            snprintf(name, sizeof name, "box-width-%d-%s", n, small ? "small" : "large");
            keep(&s, name);
        }
    }
    CHECK(w[0] < 520 && w[1] > w[0] && w[2] >= w[1]);
    pe_ui_surface_free(&s);
}

/* Every kind of screen, large and small, with nothing imported. */
static void test_every_screen(void) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeSurface pic = {0};
    PeRePics icons = {0};
    const PeReItemRules *rules = pe_re_item_rules("re2");
    static const char *const names[] = {"inventory", "map", "files", "system", "actions", "combine", "box-carried", "box-stored",
                                        "box-empty", "keys", "stages", "pause", "recovery", "help"};
    pocket(&s, (const uint16_t[]){2, 0x0F, 0x14, 0x26, 0x23, 0x35, 0x59}, 7);
    s.game = pe_re_game_named("re2");
    s.progress.pocket[2].count = 30;
    for (int i = 0; i < 24; i++) s.progress.box[i].item = (uint16_t)(1 + 2 * i), s.progress.box[i].count = 1;   /* scrolls */
    s.progress.boxed = 24;
    pe_re_inv_reset(&inv);
    for (int at = 0; at < (int)(sizeof names / sizeof *names); at++) {
        PeReMenuEvent ev;
        pe_re_menu_init(&m);
        if (at < 4) pe_re_menu_open_status(&m, at);
        else if (at < 6) {
            pe_re_menu_open_status(&m, 0);
            pe_re_menu_select(&m, &inv, &s, rules, NULL, 0, &ev);
            CHECK(pe_re_menu_screen(&m) == PE_RE_SCREEN_ITEM_ACTIONS);
            pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
            for (int r = 0; at == 5 && r < f.row_count; r++)
                if (f.rows[r].action == PE_RE_MENU_ACT_OPEN_COMBINE) { pe_re_menu_select(&m, &inv, &s, rules, NULL, r, &ev); break; }
            CHECK(at != 5 || pe_re_menu_screen(&m) == PE_RE_SCREEN_COMBINE);
        } else if (at < 9) pe_re_menu_open_item_box(&m);
        else if (at == 9) pe_re_menu_open_key_picker(&m);
        else if (at == 10) pe_re_menu_open_map(&m, 0);
        else if (at == 11) pe_re_menu_open_pause(&m);
        else if (at == 12) pe_re_menu_open_battle_recovery(&m);
        else {
            pe_re_menu_open_pause(&m);
            pe_re_menu_select(&m, &inv, &s, rules, NULL, 4, &ev);
            CHECK(pe_re_menu_screen(&m) == PE_RE_SCREEN_HELP);
        }
        if (at == 8) s.progress.boxed = 0;
        pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
        if (at == 7) {
            pe_re_menu_pane_in_frame(&m, &f, 1);
            pe_re_menu_build_frame(&m, &inv, &s, rules, NULL, &f);
            CHECK(f.active_pane == 1);
        }
        const int box = f.screen == PE_RE_SCREEN_ITEM_BOX;
        for (int small = 0; small < 2; small++) {
            const float sc = small ? 0.62f : 1.75f;
            const int w = (int)((box ? 660 : 480) * sc), h = (int)((box ? 430 : 380) * sc);
            char name[40];
            CHECK(pe_ui_surface_begin(&pic, w, h));
            pe_re_ui_draw(&pic, &f, w, h, sc, &(PeReUiDraw){.store = "no-such-store", .icons = &icons, .life = 45, .life_max = 60});
            snprintf(name, sizeof name, "screen-%s-%s", names[at], small ? "small" : "large");
            keep(&pic, name);
        }
    }
    pe_re_pics_clear(&icons);
    pe_ui_surface_free(&pic);
}

/* A made-up game's skin: its own canvas and drawing for one screen, its own colours, the rest the plain one's. */
static int s_drew, s_refuse;
static int takes_pause(const PeReUiFrame *f, const PeReSkinArt *art) { (void)art; return f->screen == PE_RE_SCREEN_PAUSE && !s_refuse; }
static unsigned look_pause(const PeReUiFrame *f, unsigned beat) { (void)f; return beat / 30; }
static int draw_pause(const PeReUiFrame *f, const PeReSkinArt *art, unsigned look, uint8_t *rgba, int w, int h) {
    s_drew++;
    CHECK(f->screen == PE_RE_SCREEN_PAUSE && art->store && look == 2 && w == 200 && h == 100);
    for (int i = 0; i < w * h; i++) rgba[4 * i] = 10, rgba[4 * i + 1] = 200, rgba[4 * i + 2] = 30, rgba[4 * i + 3] = 255;
    return 1;
}

static void test_skin(void) {
    static PeReSession s;
    static PeReUiFrame f;
    PeReInvState inv;
    PeReMenu m;
    PeSurface pic = {0};
    PeRePics icons = {0};
    PeRePics sheets[PE_RE_SKIN_SHEETS] = {0};
    const PeReUiDraw d = {.store = "no-such-store", .icons = &icons, .sheets = sheets};
    float w = 0, h = 0;

    /* the plain skin is whole: whatever a game leaves out is there */
    const PeReSkinWords *words = pe_re_skin_words(NULL);
    CHECK(!pe_re_skin_plain.window && pe_re_skin_plain.colours && pe_re_skin_plain.words && pe_re_skin_plain.page);
    for (int i = 0; i < PE_RE_SKIN_SCREENS; i++) {
        const PeReSkinScreen *screen = pe_re_skin_screen(NULL, (PeReScreenKind)i);
        CHECK(screen->w > 0 && screen->h > 0 && screen->text > 0 && screen->row > 0 && screen->row_icons > 0);
    }
    for (int i = 0; i < PE_RE_SKIN_CATEGORIES; i++) CHECK(words->category[i] && pe_re_skin_colours(NULL)->category[i].a > 0);
    for (int i = 0; i < PE_RE_SKIN_TABS; i++) CHECK(words->tab[i]);
    CHECK(pe_re_skin_screen(NULL, (PeReScreenKind)99) == &pe_re_skin_plain.screen[0]);

    /* RE2's: a file's page from ST_SUB04.C, all else the plain one's */
    const PeReSkin *re2 = pe_re_game_pack("re2")->skin;
    const PeReSkinPage *page = pe_re_skin_page(re2);
    CHECK(re2 && page != pe_re_skin_page(NULL) && page->wide == 256 && page->cover_x == 75 && page->cover_y == 30);
    CHECK(pe_re_skin_colours(re2) == pe_re_skin_colours(NULL) && pe_re_skin_words(re2) == words);

    static PeReSkinColours colours;
    colours = *pe_re_skin_colours(NULL);
    colours.panel = (PeReColour){1, 0, 1, 1};
    static PeReSkin skin;
    static const PeReSkinWindow window = {takes_pause, look_pause, draw_pause};
    skin = (PeReSkin){.colours = &colours, .screen = {[PE_RE_SCREEN_PAUSE] = {200, 100, 10, 10, 10}}, .window = &window};
    static PeReGamePack pack;
    pack = (PeReGamePack){.game = "madeup", .skin = &skin, .player_names = {"Ann", "Bob"}, .extra_player = 5, .extra_player_name = "Cat"};
    CHECK(!pe_re_game_pack_register(&pack));
    static const PeReGame game = {.game = "madeup", .title = "Made up"};
    memset(&s, 0, sizeof s);
    s.game = &game;
    pe_re_inv_reset(&inv);
    pe_re_menu_init(&m);
    pe_re_menu_open_status(&m, 0);
    static const struct { unsigned player, id; const char *name; } who[] = {{0, 0, "Ann"}, {1, 1, "Bob"}, {0, 5, "Cat"}};
    for (int i = 0; i < 3; i++) {                                        /* the pack's names, in a room without one */
        s.player = who[i].player, s.player_id = who[i].id;
        pe_re_menu_build_frame(&m, &inv, &s, NULL, NULL, &f);
        CHECK(f.skin == &skin && strstr(f.title, who[i].name));
    }
    pe_re_ui_canvas(&f, &w, &h);
    CHECK(w == 480 && h == 380);
    CHECK(pe_ui_surface_begin(&pic, 480, 380));
    pe_re_ui_draw(&pic, &f, 480, 380, 1, &d);
    CHECK(!pe_re_ui_window(&f, &d) && count_near(&pic, 255, 0, 255) > 50000);              /* its colours on the plain screen */

    pe_re_menu_open_pause(&m);
    pe_re_menu_build_frame(&m, &inv, &s, NULL, NULL, &f);
    pe_re_ui_canvas(&f, &w, &h);
    CHECK(w == 200 && h == 100);
    CHECK(pe_ui_surface_begin(&pic, 200, 100) && pe_re_ui_window(&f, &d));
    CHECK(pe_re_ui_look(&f, 29) == 0 && pe_re_ui_look(&f, 60) == 2 && pe_re_ui_draw_window(&pic, &f, 200, 100, pe_re_ui_look(&f, 60), &d));
    CHECK(s_drew == 1 && count_near(&pic, 10, 200, 30) == 200 * 100);
    CHECK(!pe_re_ui_window(&f, &(PeReUiDraw){.store = "no-such-store", .icons = &icons}));   /* a host without room for its art */
    s_refuse = 1;                                                        /* its pictures aren't there: the panel */
    CHECK(!pe_re_ui_window(&f, &d));
    pe_re_ui_draw(&pic, &f, 200, 100, 1, &d);
    CHECK(s_drew == 1 && count_near(&pic, 10, 200, 30) < 100);
    f.skin = NULL;
    CHECK(!pe_re_ui_window(&f, &d) && !pe_re_ui_look(&f, 60));
    pe_re_game_pack_unregister("madeup");
    pe_ui_surface_free(&pic);
}

/* Questions: where the cursor goes, and every answer drawn at once, the panel as tall as they need. */
static void test_choice(void) {
    static PeReChoice c;
    static PeReUiFrame f;
    PeSurface pic = {0};
    PeRePics icons = {0};
    static const char *const yes_no[] = {"Yes", "No"};
    static const char *const start[] = {"New Game: Leon A", "New Game: Claire A", "New Game: Leon B", "New Game: Claire B",
                                        "Continue current save", "Continue from last room", "Load saved game", "Back"};
    static const char *keys[38], *many[PE_RE_MENU_ROWS_MAX + 20];
    static char key[36][2], line[PE_RE_MENU_ROWS_MAX + 20][24];
    for (int i = 0; i < 36; i++) key[i][0] = (char)(i < 26 ? 'A' + i : '0' + i - 26), keys[i] = key[i];
    keys[36] = "Delete", keys[37] = "Enter";
    for (int i = 0; i < PE_RE_MENU_ROWS_MAX + 20; i++) snprintf(line[i], sizeof line[i], "Answer number %d", i + 1), many[i] = line[i];

    CHECK(!pe_re_choice_open(&c, "?", yes_no, 0, 0) && !pe_re_choice_open(&c, "?", NULL, 2, 0) && pe_re_choice_input(&c, PE_RE_UI_IN_CONFIRM, 0, 0) == -1);
    CHECK(pe_re_choice_open(&c, "Take it?", yes_no, 2, 7) && c.cursor == 0 && c.columns == 1);
    CHECK(pe_re_choice_input(&c, PE_RE_UI_IN_NONE, 0, 0) == -1 && c.cursor == 0);
    CHECK(pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, -1, 0) == -1 && c.cursor == 1);      /* round */
    CHECK(pe_re_choice_input(&c, PE_RE_UI_IN_PANE, 0, 1) == -1 && c.cursor == 0);       /* Right, as in the text box */
    CHECK(pe_re_choice_input(&c, PE_RE_UI_IN_PANE, 0, 0) == -1 && c.cursor == 1);
    CHECK(pe_re_choice_input(&c, PE_RE_UI_IN_CONFIRM, 0, 0) == 1 && pe_re_choice_input(&c, PE_RE_UI_IN_CANCEL, 0, 0) == -2);
    CHECK(pe_re_choice_open(&c, "", many, PE_RE_MENU_ROWS_MAX + 20, 3) && c.count == PE_RE_MENU_ROWS_MAX && c.columns == 1);
    pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, 6, 0); CHECK(c.cursor == 9);
    pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, -6, 0), pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, -6, 0); CHECK(c.cursor == 0);

    /* the keyboard: 8 across, 5 lines, 6 in the last; every key can be reached from every other */
    CHECK(pe_re_choice_open(&c, "Password\n> ", keys, 38, 0) && c.columns == 8);
    pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, 1, 0); CHECK(c.cursor == 8);
    c.cursor = 7, pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, -1, 0); CHECK(c.cursor == 37);   /* over the short line's end */
    c.cursor = 34, pe_re_choice_input(&c, PE_RE_UI_IN_MOVE, 1, 0); CHECK(c.cursor == 2);
    c.cursor = 37, pe_re_choice_input(&c, PE_RE_UI_IN_PANE, 0, 1); CHECK(c.cursor == 0);
    pe_re_choice_input(&c, PE_RE_UI_IN_PANE, 0, 0); CHECK(c.cursor == 37);

    static char longest[PE_RE_QUESTION_MAX + 40];
    for (size_t i = 0; i + 1 < sizeof longest; i++) longest[i] = i % 7 == 6 ? ' ' : 'w';
    const struct { const char *name, *question; const char *const *labels; int count, at; } all[] = {
        {"yesno", "Will you take the Rook Key?", yes_no, 2, 0}, {"start", "Resident Evil 2", start, 8, 1},
        {"keyboard", "The computer asks for a password.\n> NED", keys, 38, 13}, {"many", "Which one?", many, 80, 40},
        {"one", "Leon A complete", (const char *const[]){"Return to title"}, 1, 0}, {"long", longest, yes_no, 2, 1}, {"none", "", yes_no, 2, 0}};
    for (int i = 0; i < (int)(sizeof all / sizeof *all); i++)
        for (int small = 0; small < 2; small++) {
            const float sc = small ? 0.62f : 1.5f;
            float w = 0, h = 0;
            char name[40];
            CHECK(pe_re_choice_open(&c, all[i].question, all[i].labels, all[i].count, all[i].at));
            pe_re_choice_frame(&c, NULL, &f);
            CHECK(f.screen == PE_RE_SCREEN_CHOICE && f.row_count == all[i].count && !strcmp(f.rows[f.cursor].label, all[i].labels[all[i].at]));
            pe_re_ui_canvas(&f, &w, &h);
            CHECK(w == 440 && h <= 430 && (all[i].count == 80) == (h == 430));
            const int pw = (int)(w * sc), ph = (int)(h * sc);
            CHECK(pe_ui_surface_begin(&pic, pw, ph));
            pe_re_ui_draw(&pic, &f, pw, ph, sc, &(PeReUiDraw){.icons = &icons});
            /* the bar under the cursor, whole; and no letters past the last answer's line, where the hint starts */
            CHECK(count_near(&pic, 57, 90, 138) > (int)((f.columns > 1 ? 700 : 5000) * sc * sc));
            snprintf(name, sizeof name, "choice-%s-%s", all[i].name, small ? "small" : "large");
            keep(&pic, name);
        }
    /* at every window size a short list is whole: the scroll bar's place, right of the rows, has the panel's colour */
    for (int count = 1; count <= 8; count++)
        for (int step = 62; step <= 175; step++) {
            const float sc = (float)step / 100.0f;
            float w = 0, h = 0;
            pe_re_choice_open(&c, "Resident Evil 2", start, count, 0);
            pe_re_choice_frame(&c, NULL, &f);
            pe_re_ui_canvas(&f, &w, &h);
            const int pw = (int)(w * sc), ph = (int)(h * sc);
            CHECK(pe_ui_surface_begin(&pic, pw, ph));
            pe_re_ui_draw(&pic, &f, pw, ph, sc, &(PeReUiDraw){.icons = &icons});
            const uint8_t *bar = pic.pixels + ((size_t)(ph - (int)(40.0f * sc)) * (size_t)pic.w + (size_t)(pw - (int)(21.0f * sc))) * 4u;
            const uint8_t *plain = pic.pixels + ((size_t)(ph - (int)(40.0f * sc)) * (size_t)pic.w + (size_t)(pw - (int)(10.0f * sc))) * 4u;
            const uint8_t *top = pic.pixels + ((size_t)(ph - (int)(count * 28.0f * sc) - (int)(20.0f * sc)) * (size_t)pic.w + (size_t)(pw - (int)(21.0f * sc))) * 4u;
            CHECK(!(bar[0] > 200 && bar[1] < 120) && !(top[0] > 200 && top[1] < 120) && plain[0] < 60);
        }
    pe_ui_surface_free(&pic);
}

int main(void) {
    const char *disc = getenv("PE_TEST_RE2_DISC");
    const char *pre_store = getenv("PE_TEST_RE_STORE");
    test_check();
    test_rules();
    test_image();
    test_draw();
    test_box_width();
    test_every_screen();
    test_skin();
    test_choice();
    test_canvas();
    test_blink();
    test_map_rules();
    test_map_menu();
    test_map_hint();
    test_items_left();
    test_caption();
    test_item_note();
    test_pick_cards();
    if ((pre_store && *pre_store) || (disc && *disc)) test_disc(disc, pre_store);
    printf(s_fail ? "%d checks failed\n" : "re ui draw passed\n", s_fail);
    return s_fail != 0;
}
