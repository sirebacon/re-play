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
    unread_tools()
    proof_tools()
    room_report()
    print("audit tools ok")


main()
