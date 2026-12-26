#!/usr/bin/env bash
# Cached disc-test runner for RE-Play.
# Imports an RE2 disc ONCE into build/plugin/.disc-cache/<fingerprint>/ and runs all disc tests
# (re-session, re-ui-draw, re-shape, re-route) in parallel against PE_TEST_RE_STORE with zero re-import.
#
# Usage:
#   plugin/tools/audit/test-disc.sh /path/to/RE2.bin [ctest-regex]
#   plugin/tools/audit/test-disc.sh --warp 4-05 --give "0C:18" --moves 20 /path/to/RE2.bin
#   plugin/tools/audit/test-disc.sh --room 3-0A /path/to/RE2.bin   # Resumes cached checkpoint if present, else warps
#   plugin/tools/audit/test-disc.sh --checkpoints /path/to/RE2.bin # Save per-room checkpoints into cache
#   plugin/tools/audit/test-disc.sh --rebuild /path/to/RE2.bin     # Force fresh disc import
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build/plugin}"
JOBS="$(nproc 2>/dev/null || echo 4)"

force_rebuild=0
save_ckpts=0
room_target=""
warp_target=""
give_items=""
moves_cap=""
stop_at=""
set_flags=""

while [ $# -gt 0 ]; do
    case "$1" in
        --rebuild) force_rebuild=1; shift ;;
        --checkpoints) save_ckpts=1; shift ;;
        --room) room_target="$2"; shift 2 ;;
        --warp) warp_target="$2"; shift 2 ;;
        --give) give_items="$2"; shift 2 ;;
        --moves) moves_cap="$2"; shift 2 ;;
        --stop-at) stop_at="$2"; shift 2 ;;
        --set) set_flags="$2"; shift 2 ;;
        --) shift; break ;;
        -*) echo "Unknown option: $1" >&2; exit 1 ;;
        *) break ;;
    esac
done

disc="${1:-${PE_TEST_RE2_DISC:-}}"
if [ -z "$disc" ] || [ ! -e "$disc" ]; then
    echo "Usage: $0 [options] /path/to/RE2_disc [ctest-regex]" >&2
    echo "Or set PE_TEST_RE2_DISC=/path/to/RE2_disc." >&2
    exit 1
fi
regex="${2:-}"
if [ -z "$regex" ]; then
    if [ -n "$room_target$warp_target$give_items$moves_cap$stop_at$set_flags" ] || [ "$save_ckpts" -eq 1 ]; then
        regex="^re-route$"
    else
        regex="^(re-session|re-ui-draw|re-shape|re-route)$"
    fi
fi

# Ensure the disc-test executables are built
cmake --build "$BUILD_DIR" --target test-re-session test-re-ui-draw test-re-shape test-re-route -j"$JOBS"

# Cache key: disc path/size/mtime + test-re-session binary mtime
disc_key="$(python3 -c '
import hashlib, os, sys
p, b = os.path.realpath(sys.argv[1]), sys.argv[2]
st = os.stat(p)
bst = os.stat(b)
h = hashlib.sha256(f"{p}:{st.st_size}:{int(st.st_mtime)}:{int(bst.st_mtime)}".encode()).hexdigest()[:12]
print(h)
' "$disc" "$BUILD_DIR/tests/test-re-session")"

cache_dir="$BUILD_DIR/.disc-cache/$disc_key"
ckpt_dir="$cache_dir/checkpoints"

if [ "$force_rebuild" -eq 1 ] || [ ! -f "$cache_dir/re2/catalog.json" ]; then
    echo "Importing disc once into $cache_dir ..."
    rm -rf "$cache_dir"
    mkdir -p "$cache_dir"
    PE_TEST_RE_IMPORT_ONLY=1 PE_TEST_RE_STORE="$cache_dir" PE_TEST_RE2_DISC="$disc" \
        "$BUILD_DIR/tests/test-re-session"
else
    echo "Reusing cached disc store: $cache_dir"
fi

extra_env=()
if [ "$save_ckpts" -eq 1 ]; then
    mkdir -p "$ckpt_dir"
    extra_env+=("PE_TEST_RE_CHECKPOINTS=$ckpt_dir")
fi
if [ -n "$room_target" ]; then
    if [ -f "$ckpt_dir/${room_target}.resave" ]; then
        echo "Resuming cached checkpoint: $ckpt_dir/${room_target}.resave"
        extra_env+=("PE_TEST_RE_START=$ckpt_dir/${room_target}.resave")
    else
        echo "No cached checkpoint for $room_target; warping directly"
        extra_env+=("PE_TEST_RE_WARP=$room_target")
    fi
fi
[ -n "$warp_target" ] && extra_env+=("PE_TEST_RE_WARP=$warp_target")
[ -n "$give_items" ]  && extra_env+=("PE_TEST_RE_GIVE=$give_items")
[ -n "$moves_cap" ]   && extra_env+=("PE_TEST_RE_MOVES=$moves_cap")
[ -n "$stop_at" ]     && extra_env+=("PE_TEST_RE_STOP_AT=$stop_at")
[ -n "$set_flags" ]   && extra_env+=("PE_TEST_RE_SET=$set_flags")

# Run disc tests against the shared read-only store (unset PE_TEST_RE2_DISC so none re-import)
env -u PE_TEST_RE2_DISC PE_TEST_RE_STORE="$cache_dir" "${extra_env[@]}" \
    ctest --test-dir "$BUILD_DIR" -R "$regex" --output-on-failure -j"$JOBS"
