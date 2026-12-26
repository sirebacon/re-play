#!/usr/bin/env bash
# Two-stage build & test helper for RE-Play.
# Usage:
#   plugin/tools/audit/verify.sh <target>     # Fast (~1s): build re_play + matching tests, run target CTests + re-game-names
#   plugin/tools/audit/verify.sh --full       # Full pre-commit check: build all, run all CTests, refresh audit report
#   plugin/tools/audit/verify.sh              # Same as --full
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build/plugin}"
TOOL="$REPO_ROOT/plugin/tools/audit/re_play_bio2_audit.py"
BIO2_PROG="${BIO2_PROG:-/mnt/Data/Recomp Games/resident-evil-2-pc/Bio2/prog}"
JOBS="$(nproc 2>/dev/null || echo 4)"

if [ ! -d "$BUILD_DIR" ]; then
    echo "Build directory not found: $BUILD_DIR" >&2
    exit 1
fi

target="${1:---full}"

if [ "$target" = "--full" ] || [ "$target" = "full" ]; then
    cmake --build "$BUILD_DIR" -j"$JOBS"
    ctest --test-dir "$BUILD_DIR" --output-on-failure -j"$JOBS"
    if [ -d "$BIO2_PROG" ]; then
        "$REPO_ROOT/plugin/tools/audit/refresh.sh" check
        "$REPO_ROOT/plugin/tools/audit/refresh.sh"
    fi
    exit 0
fi

# Fast path: ask audit tool for the exact CTest names for this enemy or subsystem
read -r -a tests <<< "$(python3 "$TOOL" --bio2 "$BIO2_PROG" --ctest-hints "$target")"

# Build re_play + any test executables matching test-<ctest-name> that exist in CMake
build_targets=("re_play")
for t in "${tests[@]}"; do
    cand="test-$t"
    if cmake --build "$BUILD_DIR" --target help 2>/dev/null | grep -qw "$cand"; then
        build_targets+=("$cand")
    fi
done

cmake --build "$BUILD_DIR" --target "${build_targets[@]}" -j"$JOBS"

regex="$(IFS='|'; echo "${tests[*]}")"
ctest --test-dir "$BUILD_DIR" -R "^(${regex})$" --output-on-failure -j"$JOBS"
