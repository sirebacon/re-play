#!/usr/bin/env bash
# Cached disc-test runner for RE-Play.
# Imports an RE2 disc ONCE into build/plugin/.disc-cache/<fingerprint>/ and runs all disc tests
# (re-session, re-ui-draw, re-shape, re-route) in parallel against PE_TEST_RE_STORE with zero re-import.
#
# Usage:
#   plugin/tools/audit/test-disc.sh /path/to/RE2.bin [ctest-regex]
#   PE_TEST_RE2_DISC=/path/to/RE2.bin plugin/tools/audit/test-disc.sh
#   plugin/tools/audit/test-disc.sh --rebuild /path/to/RE2.bin   # Force fresh import
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$REPO_ROOT/build/plugin}"
JOBS="$(nproc 2>/dev/null || echo 4)"

force_rebuild=0
if [ "${1:-}" = "--rebuild" ]; then
    force_rebuild=1
    shift
fi

disc="${1:-${PE_TEST_RE2_DISC:-}}"
if [ -z "$disc" ] || [ ! -e "$disc" ]; then
    echo "Usage: $0 [--rebuild] /path/to/RE2_disc [ctest-regex]" >&2
    echo "Or set PE_TEST_RE2_DISC=/path/to/RE2_disc." >&2
    exit 1
fi
regex="${2:-^(re-session|re-ui-draw|re-shape|re-route)$}"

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

if [ "$force_rebuild" -eq 1 ] || [ ! -f "$cache_dir/re2/catalog.json" ]; then
    echo "Importing disc once into $cache_dir ..."
    rm -rf "$cache_dir"
    mkdir -p "$cache_dir"
    PE_TEST_RE_IMPORT_ONLY=1 PE_TEST_RE_STORE="$cache_dir" PE_TEST_RE2_DISC="$disc" \
        "$BUILD_DIR/tests/test-re-session"
else
    echo "Reusing cached disc store: $cache_dir"
fi

# Run all disc tests against the shared read-only store (unset PE_TEST_RE2_DISC so none re-import)
env -u PE_TEST_RE2_DISC PE_TEST_RE_STORE="$cache_dir" \
    ctest --test-dir "$BUILD_DIR" -R "$regex" --output-on-failure -j"$JOBS"
