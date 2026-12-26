/* An item box's lid (pe_re_fixture.c) with RE2's numbers: SCE_AT.C Item_box_entrance. */
#include <stdio.h>
#include <string.h>

#include "pe_re_fixture.h"
#include "pe_re_game_pack.h"

static int s_failed;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); s_failed = 1; } } while (0)

int main(void) {
    static PeReScdRun run;
    static PeReFlags flags;
    PeReFixture f = {0};
    const PeReFixtureRule *rule = pe_re_game_pack("re2")->fixtures;
    int16_t *lid = run.works[18 + 3], *z = &lid[PE_RE_MEMBER_CDIR_Y + 1];
    CHECK(rule != NULL);
    CHECK(!pe_re_fixture_lid(&f, rule, &run, &flags, 3));     /* no such object now: the box opens at once */
    lid[0] = 1;
    CHECK(!pe_re_fixture_lid(&f, NULL, &run, &flags, 3) && !pe_re_fixture_lid(&f, rule, &run, &flags, 40));
    pe_re_flag_set(&flags, PE_RE_FG_STOP, 3, 1);              /* a stop from before stays after */
    CHECK(pe_re_fixture_lid(&f, rule, &run, &flags, 3) && pe_re_fixture_busy(&f));
    CHECK(pe_re_flag(&flags, PE_RE_FG_STOP, PE_RE_STOP_PAD_LOCK));
    CHECK(!pe_re_fixture_lid(&f, rule, &run, &flags, 3));     /* once */
    int frames = 1;
    while (pe_re_fixture_frame(&f, rule, &run, &flags) != PE_RE_FIXTURE_LID_OPEN && frames < 200) {
        if (frames == 17) CHECK(*z == -425);                  /* 1 + 4 + ... + 49: the first past 399 */
        frames++;
    }
    CHECK(frames == 35 && *z == -902);                        /* then 52, 49, ... 1 */
    CHECK(!pe_re_fixture_busy(&f) && pe_re_flag(&flags, PE_RE_FG_STOP, 3));
    CHECK(!pe_re_flag(&flags, PE_RE_FG_STOP, PE_RE_STOP_PAD_LOCK));
    for (int i = 0; i < 3; i++) CHECK(pe_re_fixture_frame(&f, rule, &run, &flags) == PE_RE_FIXTURE_NONE && *z == -902);
    pe_re_fixture_frame(&f, rule, &run, &flags);
    CHECK(*z == 0 && f.step == 0);                            /* shut again under the screen */
    if (!s_failed) puts("fixtures: ok");
    return s_failed;
}
