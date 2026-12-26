"""The Bio2 audit's own tools on made-up source: pieces, the comparison, the suspects and the invented status."""
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools" / "audit"))
from re_play_bio2_audit import LedgerEntry, RoutineInfo, load_ledger, write_ledger_file  # noqa: E402
from re_play_chunks import chunks  # noqa: E402
from re_play_compare import compare  # noqa: E402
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
    print("audit tools ok")


main()
