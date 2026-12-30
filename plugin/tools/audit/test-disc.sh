#!/usr/bin/env bash
# Cached disc-test runner for RE-Play.
# Imports an RE2 disc ONCE into build/plugin/.disc-cache/<fingerprint>/ and runs all disc tests
# (re-session, re-ui-draw, re-shape, re-route) in parallel against PE_TEST_RE_STORE with zero re-import.
#
# Usage:
#   plugin/tools/audit/test-disc.sh /path/to/RE2.bin [ctest-regex]
#   plugin/tools/audit/test-disc.sh --list-presets
#   plugin/tools/audit/test-disc.sh --preset alligator /path/to/RE2.bin
#   plugin/tools/audit/test-disc.sh --warp 4-05 --give "0C:18" --moves 20 /path/to/RE2.bin
#   plugin/tools/audit/test-disc.sh --room 3-0A /path/to/RE2.bin   # Resumes cached checkpoint if present, else warps
#   plugin/tools/audit/test-disc.sh --checkpoints /path/to/RE2.bin # Save per-room checkpoints into cache
#   plugin/tools/audit/test-disc.sh --rebuild /path/to/RE2.bin     # Force fresh disc import
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build/plugin}"
JOBS="$(nproc 2>/dev/null || echo 4)"

print_presets() {
    cat <<'EOF'
DISC_CHECKS.md presets (use: plugin/tools/audit/test-disc.sh --preset <name> /path/to/RE2.bin):

  Fights & Enemies:
    kendo          1-01  Kendo's gunshop scene & zombies
    claire-103     1-03  Claire's 255-step loop / 9 zombies
    crows          1-09  Crows hanging/pecking
    crawler        2-0B  Floor zombie ankle-bite
    dogs           2-11  Dogs leap, corridor LOS, wall-shot checks
    kennels        2-1A  Kennels pacing/bars
    moth           6-13  Giant moth & larvae
    larvae-nest    6-14  Larvae dropping from ceiling

  Bosses:
    adult-g        3-03  Adult G + young / G1 (Leon)
    g1-claire      3-09  G1 / Adult G (Claire)
    alligator      4-0A  Alligator + canister
    g2-g3          5-09  G2 lunge/claws/roar & G3 combo/jump/finish
    g4             6-17  G4 upright/all-fours, head swells
    super-tyrant   7-02  Super Tyrant + rocket launcher
    g5             7-04  G5 + 4 arms, tunnel entrance, eyes, death

  Puzzles & Rooms:
    push-statues   1-0C  2F statues pushing puzzle
    kneel-pickup   1-16  Floor herb/ammo kneel pickup
    push-ladder    2-03  Pushing & climbing ladder
    push-crates    3-06  Sewer crates + water + falling crate
    script-door    5-03  Script-opened door into 5-08 (Claire)
    falling-crate  6-03  Lab crate drop puzzle
    lift-lab       6-05  Lab lift ride & walkway fight
EOF
}

apply_preset() {
    case "$1" in
        kendo)         room_target="1-01"; preset_moves="25" ;;
        claire-103)    room_target="1-03"; preset_moves="25" ;;
        crows)         room_target="1-09"; preset_moves="25" ;;
        crawler)       room_target="2-0B"; preset_moves="25" ;;
        dogs)          room_target="2-11"; preset_moves="25" ;;
        kennels)       room_target="2-1A"; preset_moves="25" ;;
        moth)          room_target="6-13"; preset_moves="25" ;;
        larvae-nest)   room_target="6-14"; preset_moves="25" ;;
        adult-g|g1-leon) room_target="3-03"; preset_moves="25" ;;
        g1-claire)     room_target="3-09"; preset_moves="25" ;;
        alligator)     room_target="4-0A"; preset_moves="25" ;;
        g2-g3)         room_target="5-09"; preset_moves="25" ;;
        g4)            room_target="6-17"; preset_moves="25" ;;
        super-tyrant)  room_target="7-02"; preset_moves="25" ;;
        g5)            room_target="7-04"; preset_moves="25" ;;
        push-statues)  room_target="1-0C"; preset_moves="25" ;;
        kneel-pickup)  room_target="1-16"; preset_moves="25" ;;
        push-ladder)   room_target="2-03"; preset_moves="25" ;;
        push-crates)   room_target="3-06"; preset_moves="25" ;;
        script-door)   room_target="5-03"; preset_moves="25" ;;
        falling-crate) room_target="6-03"; preset_moves="25" ;;
        lift-lab)      room_target="6-05"; preset_moves="25" ;;
        *)
            echo "Unknown preset: $1" >&2
            print_presets >&2
            exit 1
            ;;
    esac
}

force_rebuild=0
save_ckpts=0
room_target=""
warp_target=""
give_items=""
moves_cap=""
preset_moves=""
stop_at=""
set_flags=""

while [ $# -gt 0 ]; do
    case "$1" in
        --list-presets) print_presets; exit 0 ;;
        --preset) apply_preset "$2"; shift 2 ;;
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

[ -z "$moves_cap" ] && [ -n "$preset_moves" ] && moves_cap="$preset_moves"

disc="${1:-${PE_TEST_RE2_DISC:-}}"
if [ -z "$disc" ] || [ ! -e "$disc" ]; then
    echo "Usage: $0 [options] /path/to/RE2_disc [ctest-regex]" >&2
    echo "Or set PE_TEST_RE2_DISC=/path/to/RE2_disc. Run --list-presets to see named DISC_CHECKS presets." >&2
    exit 1
fi
disc="$(realpath "$disc")"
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

# a folder deeper: the game keeps its checkpoint beside the store, and two discs are tested at once
cache_dir="$BUILD_DIR/.disc-cache/$disc_key/store"
ckpt_dir="$cache_dir/checkpoints"

if [ "$force_rebuild" -eq 1 ] || [ ! -f "$cache_dir/re2/catalog.json" ]; then
    echo "Importing disc once into $cache_dir ..."
    rm -rf "$cache_dir"
    mkdir -p "$cache_dir"
    # its own checks write beside where it runs: not in the caller's folder
    (cd "$cache_dir" && PE_TEST_RE_IMPORT_ONLY=1 PE_TEST_RE_STORE="$cache_dir" PE_TEST_RE2_DISC="$disc" \
        "$BUILD_DIR/tests/test-re-session")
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
