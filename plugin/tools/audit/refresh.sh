#!/usr/bin/env bash
# One-command wrapper for the RE-Play vs Bio2-DS systemic audit tool.
# Usage:
#   plugin/tools/audit/refresh.sh                     # Refresh BIO2_SYSTEMIC_AUDIT.md + show top 10 next tasks
#   plugin/tools/audit/refresh.sh next [N]            # Show top N open gameplay gaps + parity table
#   plugin/tools/audit/refresh.sh list <target>       # List all open gameplay routines in one enemy/subsystem
#   plugin/tools/audit/refresh.sh brief <target>      # Print AI task packet for enemy/subsystem/group:routine
#   plugin/tools/audit/refresh.sh compare <group:routine>  # One RE2 routine, its tables and calls, beside our code
#   plugin/tools/audit/refresh.sh audit-numbers <target>   # Batch-scan cited routines in a group for extra constants not in RE2
#   plugin/tools/audit/refresh.sh check                    # Verify ledger integrity, 0 open combat-critical, and 0 invented rows
#   plugin/tools/audit/refresh.sh rdt [--strict]           # Scan all imported retail RE2 RDT rooms for unhandled opcodes/zones/IDs
#   plugin/tools/audit/refresh.sh suspects [file]     # Our enemy numbers with no RE2 routine named beside them
#   plugin/tools/audit/refresh.sh triage <g:r> <st> [note...]  # Record triage status (supports globs like weapons:pl_w*_t2_move)
#       (done and covered need a test that names the routine or calls ours, or "seen: <room, what>" in the note)
#   plugin/tools/audit/refresh.sh outside                  # Outside the fights: not built, not looked at, and ticked off by a note many share;
#       and everywhere: called by a routine we have with no row (calls_known.txt), named only in a comment
#       (named_known.txt), todo with no plan item
#   plugin/tools/audit/refresh.sh proof                    # Rows marked as built that nothing shows (proof_known.txt)
#   plugin/tools/audit/refresh.sh settings                 # Settings a player chooses that nothing reads (settings_known.txt)
#   plugin/tools/audit/refresh.sh unread [--all]           # Room data we read and never use (unread_known.txt)
#   plugin/tools/audit/refresh.sh rooms [1-01] [option...] # Every room against its own data -> build/room-report.md
#       (RE_STORE: the imported store; RE_SAVES: folders of .resave files, with : between them)
#   plugin/tools/audit/refresh.sh sort [EM10]              # The enemy routines nothing names, sorted: empty, small, and one job per behaviour
#   plugin/tools/audit/refresh.sh moves [EM10]             # The animations RE2 plays on each enemy that ours never does, and ours it never does
#       (moves --update STORE re-reads the ones our profiles pick, after a change to pe_src_re2_enemies.c)
#   plugin/tools/audit/refresh.sh reach [EM10] [--all]     # Whether RE2 can ever do those: in play, only in a script, or never (needs the discs, ~80s for all)
#   plugin/tools/audit/refresh.sh hook EM10:Em10_mv0d [--start rush]  # All it takes to hook one up; --start makes its files, clips and test
#   plugin/tools/audit/refresh.sh verify [target|--full]       # Fast targeted build+CTest (~1s) or full suite + refresh
#       (todo | invented | done | covered | na | psx-only | bonus-mode; invented = works, on made-up numbers)
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
TOOL="$REPO_ROOT/plugin/tools/audit/re_play_bio2_audit.py"
BIO2_PROG="${BIO2_PROG:-/mnt/Data/Recomp Games/resident-evil-2-pc/Bio2/prog}"
DECOMP_DIR="${DECOMP_DIR:-/mnt/Data/Recomp Games/resident-evil-2-dualshock-decomp}"
DECOMP_ARGS=()
if [ -d "$DECOMP_DIR" ]; then
    DECOMP_ARGS=(--decomp "$DECOMP_DIR")
fi

if [ ! -d "$BIO2_PROG" ]; then
    echo "Bio2/prog directory not found at: $BIO2_PROG" >&2
    echo "Set BIO2_PROG=/path/to/Bio2/prog and retry." >&2
    exit 1
fi

cmd="${1:-refresh}"
shift || true

case "$cmd" in
    refresh)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --md "$REPO_ROOT/plugin/docs/BIO2_SYSTEMIC_AUDIT.md" >/dev/null
        echo "Updated plugin/docs/BIO2_SYSTEMIC_AUDIT.md"
        python3 "$TOOL" --bio2 "$BIO2_PROG" --next "${1:-10}"
        ;;
    next)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --next "${1:-10}"
        ;;
    list)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --list "$@"
        ;;
    brief)
        python3 "$TOOL" --bio2 "$BIO2_PROG" "${DECOMP_ARGS[@]}" --brief "$@"
        ;;
    rdt)
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_rdt_audit.py" "$@"
        ;;
    compare)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --compare "$@"
        ;;
    audit-numbers)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --audit-numbers "$@"
        ;;
    check)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --check "$@"
        ;;
    suspects)
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_suspects.py" "$BIO2_PROG" "$@"
        ;;
    triage)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --triage "$@"
        ;;
    outside)
        python3 "$TOOL" --bio2 "$BIO2_PROG" --outside
        ;;
    proof)
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_proof.py" "$@"
        ;;
    settings)
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_settings.py" "$@"
        ;;
    unread)
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_unread.py" "$@"
        ;;
    rooms)
        store="${RE_STORE:-$HOME/.local/share/Parasite Eve/import/store}"
        args=()
        if [[ "${1:-}" =~ ^[1-7]-[0-9A-Fa-f]{2}$ ]]; then args+=(--room "$1"); shift; fi
        if [ -n "${RE_SAVES:-}" ]; then IFS=: read -r -a folders <<< "$RE_SAVES"; args+=(--saves "${folders[@]}"); fi
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_rooms.py" "$store" "${args[@]}" "$@"
        ;;
    sort|moves|hook|reach)
        python3 "$REPO_ROOT/plugin/tools/audit/re_play_$cmd.py" "$BIO2_PROG" "$@"
        ;;
    verify)
        exec "$REPO_ROOT/plugin/tools/audit/verify.sh" "$@"
        ;;
    *)
        python3 "$TOOL" --bio2 "$BIO2_PROG" "$cmd" "$@"
        ;;
esac
