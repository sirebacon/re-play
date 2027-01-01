"""The Bio2 audit's own tools on made-up source: pieces, the comparison, the suspects and the invented status."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "audit"))
from re_play_bio2_audit import LedgerEntry, RoutineInfo, load_ledger, write_ledger_file  # noqa: E402
from re_play_chunks import chunks  # noqa: E402
from re_play_compare import compare  # noqa: E402
import re_play_proof as proof  # noqa: E402
import re_play_rooms as rooms  # noqa: E402
from re_play_bio2_audit import refuse_unproven  # noqa: E402
import re_play_bio2_audit as audit  # noqa: E402
import re_play_hook as hook  # noqa: E402
import re_play_moves as moves
import re_play_reach as reach  # noqa: E402
import re_play_sort as sort  # noqa: E402
import re_play_gaps as gaps  # noqa: E402
import re_play_settings as settings  # noqa: E402
from re_play_unread import fields, operands_read  # noqa: E402
from re_play_suspects import invented, known, suspects  # noqa: E402

THEIRS = """
static UCHAR Em99_tbl[2] = { 77, 88 };
static VOID (*Em99_jmp[1])(VOID) = { &Em99_hit };
static VOID Em99_help(ENEMY_WORK* pEm)
{
    pEm->Timer = 41;
}
// takes life
static VOID Em99_hit(ENEMY_WORK* pEm)
{
    if (pEm->L_pl < 2345) { Em99_help(pEm); pEm->Life = Em99_tbl[0]; }   /* 999 "}" */
}
"""
OURS = """/* EM99.C Em99_hit: near ones are hurt. */
int hit(int d) {
    return d < near_of(0) ? 77 : 6;
}

/* EM99.C: only the file */
static const Prof k_prof = {
    .arm_pct = 45, .full_pct = 100,
};
static int bare(int d) {
    if (rnd() < 0.25) return 1;
    return d < 3000;   /* Em99_help */
}
int by_code(int roll) { return Em99_hit(roll < 30); }
"""


FOE = """
static CODE_PTR Em98_routine_0[2] = { &Em98_Init, &Em98_Move };
static CODE_PTR Em98_mv[3] = { &Em98_mv00, &Em98_mv01, &Em98_mv02 };
static CODE_PTR Em98_dm[2] = { &Em98_dm00, &Em98_dm01 };
static UCHAR Em98_mot[2] = { 20, 21 };
VOID EM_MAIN(ENEMY_WORK* pEm) { Em98_routine_0[pEm->Routine_0](pEm, pEm->pSub0_kan_t_ptr, pEm->pSub0_seq_t_ptr); G.x = 1; }
static VOID Em98_Init(ENEMY_WORK* pEm, ULONGPTR Kan) { pEm->Life = 9; pEm->Routine_1 = 2; }
static VOID Em98_Move(ENEMY_WORK* pEm, ULONGPTR Kan) { Em98_mv[pEm->Routine_1](pEm, Kan, Seq); Em98_dm[pEm->Routine_1 - 1](pEm, Kan, Seq); }
static VOID Em98_mv00(ENEMY_WORK* pEm, ULONGPTR Kan) { }
static VOID Em98_mv01(ENEMY_WORK* pEm, ULONGPTR Kan) { Em98_mv02(pEm); }
static VOID Em98_mv02(ENEMY_WORK* pEm, ULONGPTR Kan)
{
    UCHAR Near[2][2] = { { 5, 50 }, { 6, 60 } };
    switch (pEm->Routine_2)
    {
    case 0:
        *(LONG*)&pEm->Move_no = ((Rnd() & 7) << 8) + 0xF000A;
        pEm->Timer0 = 30;
        Snd_se_enem(4, pEm);
    case 1:
        if (Joint_move(pEm, Kan, Seq, 0x100)) { *(LONG*)&pEm->Move_no = Em98_mot[Rnd() & 1] + 0x70000; Em98_help(pEm); }
        Joint_move(pEm, (ULONGPTR)pEm->pKan_t_ptr, Seq, 0x100);
        break;
    case 2:
        *(LONG*)&pEm->Move_no = Near[pEm->Timer1][0] + 0x30000;
        Joint_move(pEm, Kan, Seq, 0x100);
    }
}
static VOID Em98_help(ENEMY_WORK* pEm) { pEm->Move_no = pEm->Timer3; pEm->Spd_x = 7; }
static VOID Em98_dm01(ENEMY_WORK* pEm) { Mot_play(pEm, 3, 0, 0); pEm->Life = 1; }
static VOID Em98_pldm00(PLAYER_WORK* pEm) { pEm->Move_no = 99; pEm->Life = 1; }
"""
CLIPS = """static const PeReBattleClip *battle_clips(unsigned kind, int behaviour, unsigned *n) {
    static const uint8_t k_falls[] = {2, 3};
    static const PeReBattleClip k_crawler[] = {{"crawl", 5, "sub0"}, {"falls", 1, "sub0", k_falls, sizeof k_falls}};
    static const PeReBattleClip k_dog[] = {{"dog_14", 14}};
    *n = 0;
    if (kind >= 0x10 && kind < 0x20) return CLIPS(k_crawler);
    switch (kind) {
    case 0x20: return CLIPS(k_dog);
    default: return NULL;
    }
}
#undef CLIPS
"""


def move_tools():
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "EM98.C").write_text(FOE)
        files = moves.source(Path(folder), "EM98")
        plays = {n: p for n, (_, p) in moves.re2_moves(Path(folder), "EM98").items()}
    assert plays["Em98_mv02"].moves == {("sub0", 10), ("own", 20), ("own", 21), ("sub0", 5), ("sub0", 6)}, plays
    assert plays["Em98_dm01"].moves == {("sub0", 3)} and plays["Em98_help"].unsure == ["pEm->Timer3"], plays
    assert "Em98_pldm00" not in plays                        # the player's clip, not the enemy's

    w = sort.web(files)
    size = {n: sort.weigh(c, bool(w.users[n])) for n, c in w.pieces.items() if c.is_function}
    assert (size["Em98_mv00"], size["Em98_mv01"], size["Em98_mv02"]) == ("empty", "small", "real"), size
    assert size["Em98_pldm00"] == "small", size              # nothing runs it
    assert sort.head_of("Em98_help", w) == "Em98_mv02" and sort.head_of("Em98_mv02", w) == "Em98_mv02"

    assert hook.set_off("Em98_dm01", w) == ["Em98_dm[pEm->Routine_1 - 1]: weapon 2 (handgun)"], hook.set_off("Em98_dm01", w)
    assert any("Em98_mv[pEm->Routine_1]: 2; sent there by Em98_Init" == x for x in hook.set_off("Em98_mv02", w))
    does = hook.steps(["Em98_mv02"], w, {"Em98_mv02": sorted(plays["Em98_mv02"].moves)})
    assert does[0].plays == [("sub0", 10)] and does[0].does == ["sound 4", "waits 30"], does

    scene = """
        static const int picks[] = {4, 5, 4, 5};
        out.move = current;
        out.move = picks[rnd(ctx) & 3];
        out.move = 14;
    """
    assert moves.scene_moves(scene) == {("own", 4), ("own", 5), ("own", 14)}
    assert moves.rule_clips(CLIPS)[0x12] == {("sub0", 5), ("sub0", 1), ("sub0", 2), ("sub0", 3)}
    for group, move in (("EM10", ("sub0", 10)), ("EM10", ("own", 6)), ("EM20", ("own", 8)), ("EM29", ("own", 3))):
        text, _ = hook.add_clip(CLIPS, group, move, "rush")
        assert move in moves.rule_clips(text)[int(group[2:], 16)], text
        assert hook.add_clip(text, group, move, "rush")[0] == text      # once is enough
    made = hook.skeleton("rush", "EM98", "EM98.C", "Em98_mv02", does)
    assert sorted(made) == ["enemy/pe_enemy_rush_re2.c", "enemy/pe_enemy_rush_re2.h", "tests/pe_enemy_rush_test.c"]


PROWLER = """
static CODE_PTR Em3c_routine_0[4] = { &Em3c_Init, &Em3c_Move, &Em3c_Damage, &Em3c_Die };
static CODE_PTR Em3c_mv[9] = { &Em3c_mv00, &Em3c_mv01, &Em3c_mv02, &Em3c_mv03, &Em3c_mv04, &Em3c_mv05, &Em3c_mv06, &Em3c_mv07, &Em3c_mv08 };
static CODE_PTR Em3c_dm[3] = { &Em3c_dm_back, &Em3c_dm_down, &Em3c_dm_no };
VOID EM_MAIN(ENEMY_WORK* pEm) { Em3c_routine_0[pEm->Routine_0](pEm, 0, 0); }
static VOID Em3c_Init(ENEMY_WORK* pEm)
{
    *(LONG*)&pEm->Routine_0 = 1;
    switch (pEm->Type & 0x3F) { case 0: pEm->Routine_1 = 1; break; case 5: pEm->Routine_1 = 5; }
}
static VOID Em3c_Move(ENEMY_WORK* pEm) { Em3c_mv[pEm->Routine_1](pEm, 0, 0); }
static VOID Em3c_blood(ENEMY_WORK* pEm) { if (pEm->Damage_no % 3) { return; } G.Red = 1; }
static VOID Em3c_Damage(ENEMY_WORK* pEm)
{
    if (pEm->Routine_1 != 0xFF) { Em3c_blood(pEm); pEm->Routine_1 = 0xFF; Em3c_pick(pEm); }
    Em3c_dm[pEm->Dm_way](pEm, 0, 0);
}
static VOID Em3c_pick(ENEMY_WORK* pEm) { pEm->Dm_way = pEm->Life > 5 ? 2 : 0; }
static VOID Em3c_Die(ENEMY_WORK* pEm) { if (pEm->Routine_1 == 9) { pEm->Move_no = 9; } }
static VOID Em3c_dm_back(ENEMY_WORK* pEm) { pEm->Move_no = 11; *(LONG*)&pEm->Routine_0 = 0x201; }
static VOID Em3c_dm_down(ENEMY_WORK* pEm) { pEm->Move_no = 12; }
static VOID Em3c_dm_no(ENEMY_WORK* pEm) { *(LONG*)&pEm->Routine_0 = pEm->Tmp_routine; Em3c_mv[pEm->Routine_1](pEm, 0, 0); }
static VOID Em3c_mv00(ENEMY_WORK* pEm) { }
static VOID Em3c_mv01(ENEMY_WORK* pEm) { if (pEm->L_pl < 900) { *(LONG*)&pEm->Routine_0 = 0x601; } }
static VOID Em3c_mv02(ENEMY_WORK* pEm) { pEm->Move_no = 2; }
static VOID Em3c_mv03(ENEMY_WORK* pEm) { pEm->Move_no = 3; *(LONG*)&pEm->Routine_0 = 0x401; }
static VOID Em3c_mv04(ENEMY_WORK* pEm) { pEm->Move_no = 4; }
static VOID Em3c_mv05(ENEMY_WORK* pEm) { pEm->Move_no = 5; }
static VOID Em3c_mv06(ENEMY_WORK* pEm)
{
    ENEMY_WORK* pT;
    pT = G.pEnemy[0];
    *(LONG*)&pT->Routine_0 = 0x801;
    pT = EM3C_Set_enemy_work(0x3D, pEm);
    pT->Type = 2;
}
static VOID Em3c_mv07(ENEMY_WORK* pEm) { pEm->Move_no = 7; }
static VOID Em3c_mv08(ENEMY_WORK* pEm) { pEm->Move_no = 8; }
"""
CHICK = """
VOID EM_MAIN(ENEMY_WORK* pEm) { if (pEm->Type == 2) { Em3d_hop(pEm); } else { Em3d_sit(pEm); } }
static VOID Em3d_hop(ENEMY_WORK* pEm) { pEm->Move_no = 1; }
static VOID Em3d_sit(ENEMY_WORK* pEm) { pEm->Move_no = 2; }
"""


def reach_tools():
    """What an enemy's own code can come to, on two made-up ones."""
    place = bytes([0x44, 0, 1, 0x3C]) + bytes(18)
    here = reach.Rooms({}, {})
    size = reach.rdt.RE2_OP_SIZES
    place = place[:size[0x44]].ljust(size[0x44], b"\0")
    work, member = bytes([0x2E, 3, 1]).ljust(size[0x2E], b"\0"), bytes([0x34, 3, 7, 0]).ljust(size[0x34], b"\0")
    routine = place + work + member + b"\x01".ljust(size[1], b"\0")
    reach.read_room([len(b"xx").to_bytes(2, "little") + routine], "1-01", here)
    assert here.placed == {(0x3C, 0): {"1-01"}} and here.told == {(0x3C, 0, 1, 7): {"1-01"}}, here
    with tempfile.TemporaryDirectory() as folder:
        (Path(folder) / "EM3C.C").write_text(PROWLER)
        (Path(folder) / "EM3D.C").write_text(CHICK)
        (Path(folder) / "PL_WEP.C").write_text("VOID Hit(VOID) { pBest->Tmp_routine = *(ULONG*)&pBest->Routine_0; pBest->Routine_1 = 3; }\n")
        r = reach.Reach(reach.World(Path(folder), here))
        every = {g: {k for k in r.w.enemy(g).routines} for g in ("EM3C", "EM3D")}
        r.find(every)
    tier = {k[1]: (r.ways[g][k].tier if k in r.ways[g] else "never") for g in every for k in every[g]}
    assert tier["Em3c_mv01"] == "play" and tier["Em3c_mv06"] == "play", tier
    assert tier["Em3c_mv05"] == "unplaced" and tier["Em3c_mv07"] == "script", tier      # no room has type 5; a script says 7
    assert tier["Em3c_mv08"] == "play", tier                                    # one of its own sort sets it
    assert tier["Em3c_dm_back"] == tier["Em3c_dm_no"] == tier["Em3c_mv02"] == "play", tier            # past a helper that can return early
    assert tier["Em3c_mv03"] == tier["Em3c_mv04"] == tier["Em3c_dm_down"] == "never", tier   # going back to what it did adds nothing
    assert tier["Em3d_hop"] == "play" and tier["Em3d_sit"] == "unplaced", tier   # called in as type 2
    way = r.ways["EM3C"]["EM3C.C", "Em3c_mv06"]
    assert way.route == ["placed as 3C/0 0:0", "its own 1:1", "its own 1:6"] and way.rooms == {"1-01"}, way


def unread_tools():
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        (root / "runtime").mkdir()
        (root / "runtime" / "a.h").write_text("typedef struct { int pose, used; /* pose */ short left; } Start;\n")
        (root / "runtime" / "a.c").write_text("void in(Start *s) { s->pose = 1; s->used = 2; s->left--; }\n"
                                              "int out(Start *s) { return s->used; } /* s->pose */\n")
        assert sorted(fields(root)) == ["Start.left", "Start.pose"], fields(root)
    got, whole = operands_read("int f(T *task) { UCHAR *p = task->Data; g(p[1], S16(p + 2)); task->Data += 6; }")
    assert got == {1, 2, 3} and not whole, (got, whole)
    assert operands_read("int f(T *task) { UCHAR *p = task->Data; g(p); }")[1]


def proof_tools():
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        (root / "enemy").mkdir(), (root / "tests").mkdir()
        (root / "enemy" / "a.c").write_text("/* EM99.C Em99_hit */\nint hit(int d) { return d; }\n"
                                            "/* EM99.C Em99_run */\nint run(int d) { return d; }\nint far_off(void) { return 1; }\n")
        (root / "tests" / "t.c").write_text("int main(void) { return hit(1) + far_off(); } /* Em99_seen */\n")
        built = [("EM99", "Em99_hit", ""), ("EM99", "Em99_run", ""), ("EM99", "em99_SEEN", ""), ("EM99", "Em99_far", "in far_off"), ("EM99", "Em99_say", "a hit"),
                 ("EM99", "Em99_eye", "seen: 1-01, it falls"), ("EM99", "Em99_word", "all done")]
        assert proof.unproven(built, root) == ["EM99:Em99_run", "EM99:Em99_say", "EM99:Em99_word"], proof.unproven(built, root)
        refuse_unproven("EM99", ["Em99_hit"], "done", "", root)
        refuse_unproven("EM99", ["Em99_run"], "todo", "", root)
        try:
            refuse_unproven("EM99", ["Em99_hit", "Em99_run"], "covered", "works", root)
        except SystemExit as e:
            assert "Em99_run" in str(e) and "Em99_hit" not in str(e), e
        else:
            raise AssertionError("a routine nothing shows was marked as built")


def room_report():
    log = ("pe_re_play: in room 1-01, player 0\n"
           "pe_re_play: clip: EM48 slot 0 move 10 frame 3 of 20 in own:roomanim/101\n"
           "pe_re_play: in room 1-02, player 0\n"
           "pe_re_play: draws: EM10 slot 1 in no clip\n"
           "pe_re_play: draws: EM10 slot 2 in no clip, posed by the scripts\n"
           "pe_re_play: clip: EM45 slot 255 move 2 frame 0 of 9 in own:enemy/em45/sub0, NOT FOUND: from the model's list\n")
    drew = rooms.drawn(log, "a.log")
    assert [(r.room, r.status) for r in drew] == [("1-01", "ok"), ("1-01", "ok"), ("1-02", "ok"), ("1-02", "note"), ("1-02", "bad")], drew
    data = rooms.parse("1-01\t1\tdata\tok\t\t\n1-01\t0\tdata\tok\t\t1 placed\n1-02\t0\tdata\tok\t\t\n1-03\t0\tdata\tok\t\t\n"
                       "1-04\t0\tdata\tok\t\t\n1-04\t0\tx/1-04.resave\tbad\tpose\tEM48 has no clip\nnoise\n")
    text = rooms.report(data, drew)
    for part in ("5 rooms: 1 fine, 2 wrong, 2 checked by their data only", "- **1-04** pose: EM48 has no clip (1 way in)",
                 "| 1-01 | A | fine | not checked | fine |", "| 1-01 | B | fine | not checked | not checked |", "| 1-02 | A | fine | not checked | **wrong** |",
                 "| 1-04 | A | fine | **wrong** (1) | not checked |"):
        assert part in text, (part, text)


def main():
    found = {c.name: c for c in chunks(THEIRS)}
    assert list(found) == ["Em99_tbl", "Em99_jmp", "Em99_help", "Em99_hit"], list(found)
    assert found["Em99_hit"].is_function and not found["Em99_tbl"].is_function
    assert found["Em99_hit"].text.startswith("// takes life") and found["Em99_hit"].text.rstrip().endswith("}")
    declared = chunks("void f(int a[3]);\ntypedef struct { int x; } T;\n#define M(x) { x\nint g(void) { return 1; }\n")
    assert [(c.name, c.is_function) for c in declared] == [("f", False), ("T", False), ("g", True)], declared

    with tempfile.TemporaryDirectory() as folder:
        root, bio2 = Path(folder) / "plugin", Path(folder) / "prog"
        (root / "enemy").mkdir(parents=True), bio2.mkdir()
        (bio2 / "EM99.C").write_text(THEIRS.replace("\n", "\r\n"), newline="")
        (root / "enemy" / "a_re2.c").write_text(OURS)
        (root / "enemy" / "b_re2.c").write_text("int near_of(int k) { return 2345; }\n")

        text = compare("EM99:em99_HIT", bio2, ["EM99.C"], "invented", "why", root)
        for part in ("**invented** why", "Em99_tbl[2]", "`Em99_help` EM99.C", "pEm->Timer = 41", "`Em99_jmp` EM99.C",
                     "`hit` enemy/a_re2.c:2", "`near_of` enemy/b_re2.c:1"):
            assert part in text, (part, text)
        assert "not in ours: 88 (0x58)\n" in text and "not in RE2's: 6, 30 (0x1E)\n" in text, text
        try:
            compare("EM99:Em99_hi", bio2, ["EM99.C"], root=root)
            raise AssertionError("an unknown routine passed")
        except ValueError as e:
            assert "Em99_hit" in str(e)

        rows = [(s.name, s.kind) for s in suspects({"Em99_hit", "Em99_help"}, root)]
        assert rows == [("k_prof", "share"), ("by_code", "chance")], rows          # the file alone, or code, is no source
        rows = [s.name for s in suspects({"Em99_hit"}, root, {("enemy/a_re2.c", "k_prof")})]
        assert rows == ["bare", "bare", "by_code"], rows

        ledger = Path(folder) / "ledger.tsv"
        write_ledger_file(ledger, {("EM99", "em99_hit"): LedgerEntry("EM99", "Em99_hit", "invented", "why")})
        assert load_ledger(ledger)[("EM99", "em99_hit")].status == "invented" and invented(ledger) == {"em99_hit"}
        notes = Path(folder) / "known.txt"
        notes.write_text("# why\nenemy/a_re2.c\tbare\tours\n")
        assert known(notes) == {("enemy/a_re2.c", "bare")}

    routine = RoutineInfo("EM99", "EM99.C", "Em99_hit", 1, 2, "attack", cited_in=["enemy/a_re2.c"])
    assert routine.resolved
    routine.ledger_status = "invented"          # a comment that names it doesn't make it right
    assert not routine.resolved and routine.is_open_gameplay
    move_tools()
    reach_tools()
    unread_tools()
    proof_tools()
    room_report()
    outside_tools()
    gaps_tools()
    settings_tools()
    print("audit tools ok")



def outside_tools() -> None:
    """Outside the fights: a source file nothing scans, and rows ticked off together that nobody looked at."""
    with tempfile.TemporaryDirectory() as folder:
        for name in ("EM99.C", "SPL.C", "EM_SUB.C", "NEW.C"):
            (Path(folder) / name).write_text("")
        assert audit.unscanned_files(Path(folder)) == ["NEW.C"]           # an enemy's file has its own scan
        plugin = Path(folder) / "plugin"
        (plugin / "tests").mkdir(parents=True)
        (plugin / "tests" / "a_test.c").write_text("/* Spl_d */")

        def row(name: str, note: str, cited: bool = False) -> RoutineInfo:
            return RoutineInfo("partners", "SPL.C", name, 1, 2, "helper", cited_in=["a.c"] if cited else [],
                               ledger_status="covered", ledger_note=note)
        rows = [row("Spl_a", "all of it"), row("Spl_b", "all of it"), row("Spl_c", "all of it", True), row("Spl_d", "all of it"),
                row("Spl_e", "its own"), row("Spl_f", "all of it, seen: 1-01")]
        group = audit.GroupSummary(group_id="partners", name="People", kind="subsystem", files=["SPL.C"], routines=rows)
        assert [r.name for r in audit.vague_rows([group], plugin)] == ["Spl_a", "Spl_b"]
        alone = [rows[0], rows[4]]                                          # a note no other row has
        assert not audit.vague_rows([audit.GroupSummary(group_id="partners", name="People", kind="subsystem", files=[], routines=alone)], plugin)
        rows[4].ledger_status = "todo"
        report = audit.outside_report([group], Path(folder), plugin)
        assert "NEW.C" in report and "partners:Spl_e  its own" in report and "Spl_a, Spl_b" in report
    assert audit.detect_boilerplate("STAGE6.C", "Stage6_draw") == "bonus-mode"
    assert audit.detect_boilerplate("ST_SUB00.C", "St_com_mix") == ""     # a menu isn't skipped for its file's name



def gaps_tools() -> None:
    """The ways a routine looked covered and wasn't (PLAN 36): under a built caller, named only in a comment, unplanned."""
    assert not gaps.real("{ return 1; }") and not gaps.real("{ int x; f(x); }") and gaps.real("{ a = 1; /* b; c; */ f(a); }")

    def rtn(name: str, status: str = "", note: str = "", cited: bool = False, file: str = "EM99.C", group: str = "EM99") -> RoutineInfo:
        return RoutineInfo(group, file, name, 1, 2, "helper", cited_in=["a.c"] if cited else [], ledger_status=status, ledger_note=note)
    main_ = rtn("Em99_main", "covered", "ours")
    callees = [rtn("Em99_fx"), rtn("Em99_done", "covered", "ours too"), rtn("Em99_na", "na", "the host's"),
               rtn("Em99_na2", "na", "called from Em99_main: the host's"), rtn("Em99_thin"), rtn("Em99_ptr"),
               rtn("Shadow", file="EM99_SUB.C"), rtn("Em99_said", "", "", True)]
    other = rtn("Shadow", "", "", False, "EM98.C", "EM98")
    bodies = {("EM99.C", "Em99_main"): "{ Em99_fx(p); Em99_done(p); Em99_na(p); Em99_na2(p); Em99_thin(p); "
                                       "p->f = Em99_ptr; p->g = Shadow; Em99_said(p); /* Em99_gone(p); */ }",
              ("EM99.C", "Em99_thin"): "{ return; }"}
    for r in callees + [other]:
        bodies.setdefault((r.file_name, r.name), "{ a = 1; b = 2; }")
    groups = [audit.GroupSummary(group_id="EM99", name="x", kind="enemy", files=[], routines=[main_] + callees),
              audit.GroupSummary(group_id="EM98", name="y", kind="enemy", files=[], routines=[other])]
    web = gaps.Web(Path("."), groups, bodies)
    found = [(c.name, c.file_name) for _, c in gaps.under_built(groups, web)]
    assert found == [("Em99_fx", "EM99.C"), ("Em99_na", "EM99.C"), ("Em99_ptr", "EM99.C"), ("Shadow", "EM99_SUB.C")], found

    menus = [audit.GroupSummary(group_id="menus", name="m", kind="subsystem", files=[], routines=[
        rtn("St_a", cited=True, group="menus"), rtn("St_b", cited=True, group="menus"), rtn("St_c", "covered", "x", True, group="menus")])]
    assert [r.name for r in gaps.named_only(menus, {"st_b"})] == ["St_a"]          # St_b is in our code, St_c has a row

    plan = "| # | What |\n|---|---|\n| 7 | **A thing.** |\n"
    todo = [rtn("Em99_p", "todo", "waits (PLAN 7)"), rtn("Em99_q", "todo", "waits (PLAN 8)"), rtn("Em99_r", "todo", "waits")]
    left = gaps.unplanned([audit.GroupSummary(group_id="EM99", name="x", kind="enemy", files=[], routines=todo)], plan)
    assert [r.name for r in left] == ["Em99_q", "Em99_r"]


def settings_tools() -> None:
    """A setting the player picks that nothing reads, as MONAURAL was until 44f8edd."""
    with tempfile.TemporaryDirectory() as folder:
        runtime = Path(folder) / "runtime"
        runtime.mkdir()
        (runtime / "x.h").write_text("typedef struct XSettings {\n    uint8_t a, b;  /* a; */\n    int c[2];\n} XSettings;\n")
        (runtime / "x.c").write_text("void save(XSettings *s) { put(s->a); put(s->c[0]); }\n")
        (runtime / "y.c").write_text("void play(const XSettings *s) { if (s->b) mono(); }  /* s->a */\n")
        sources = sorted(runtime.glob("*.[ch]"))
        assert settings.settings(sources) == {"x:XSettings": ["a", "b", "c"]}, settings.settings(sources)
        assert settings.unread(sources) == ["XSettings.a", "XSettings.c"], settings.unread(sources)


main()
