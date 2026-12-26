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
#   plugin/tools/audit/refresh.sh suspects [file]     # Our enemy numbers with no RE2 routine named beside them
#   plugin/tools/audit/refresh.sh triage <g:r> <st> [note...]  # Record triage status (supports globs like weapons:pl_w*_t2_move)
#   plugin/tools/audit/refresh.sh verify [target|--full]       # Fast targeted build+CTest (~1s) or full suite + refresh
#       (todo | invented | done | covered | na | psx-only | bonus-mode; invented = works, on made-up numbers)
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
TOOL="$REPO_ROOT/plugin/tools/audit/re_play_bio2_audit.py"
BIO2_PROG="${BIO2_PROG:-/mnt/Data/Recomp Games/resident-evil-2-pc/Bio2/prog}"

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
        python3 "$TOOL" --bio2 "$BIO2_PROG" --brief "$@"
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
    verify)
        exec "$REPO_ROOT/plugin/tools/audit/verify.sh" "$@"
        ;;
    *)
        python3 "$TOOL" --bio2 "$BIO2_PROG" "$cmd" "$@"
        ;;
esac
