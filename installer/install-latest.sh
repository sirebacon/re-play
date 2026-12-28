#!/bin/sh
# One-line installer/updater for RE-Play on Linux (x86-64, arm64) and macOS.
# Usage:
#   curl -fsSL https://raw.githubusercontent.com/sirebacon/re-play/main/installer/install-latest.sh | sh
# Optional env vars:
#   RE_PLAY_REPO    GitHub owner/repo (default: sirebacon/re-play)
#   RE_PLAY_VERSION Specific tag such as v0.6.4 (default: latest release)
set -eu

REPO="${RE_PLAY_REPO:-sirebacon/re-play}"

die() { printf 'RE-Play installer: %s\n' "$*" >&2; exit 1; }

detect_system() {
    os="$(uname -s)"
    arch="$(uname -m)"
    case "$os" in
        Linux)
            case "$arch" in
                x86_64|amd64) printf 'linux' ;;
                aarch64|arm64) printf 'linux-arm64' ;;
                *) die "unsupported Linux architecture: $arch" ;;
            esac
            ;;
        Darwin)
            printf 'macos'
            ;;
        *)
            die "unsupported OS: $os (use installer/install-latest.ps1 on Windows)"
            ;;
    esac
}

fetch() {
    url="$1"
    out="$2"
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL -H "User-Agent: re-play-installer" "$url" -o "$out"
    elif command -v wget >/dev/null 2>&1; then
        wget -qO "$out" "$url"
    else
        die "curl or wget is required"
    fi
}

verify_sha256() {
    file="$1"
    sums="$2"
    name="$(basename "$file")"
    expected="$(awk -v f="$name" '$2 == f || $2 == "*" f { print $1; exit }' "$sums")"
    [ -n "$expected" ] || die "checksum for $name not found in SHA256SUMS"
    if command -v sha256sum >/dev/null 2>&1; then
        actual="$(sha256sum "$file" | awk '{ print $1 }')"
    elif command -v shasum >/dev/null 2>&1; then
        actual="$(shasum -a 256 "$file" | awk '{ print $1 }')"
    else
        die "sha256sum or shasum is required to verify the download"
    fi
    [ "$actual" = "$expected" ] || die "SHA-256 mismatch for $name (expected $expected, got $actual)"
}

extract_zip() {
    zip="$1"
    dest="$2"
    if command -v unzip >/dev/null 2>&1; then
        unzip -qo "$zip" -d "$dest"
    elif command -v python3 >/dev/null 2>&1; then
        python3 -m zipfile -e "$zip" "$dest"
    else
        die "unzip or python3 is required to extract $zip"
    fi
}

SYS="$(detect_system)"
TMP="$(mktemp -d "${TMPDIR:-/tmp}/re-play-install.XXXXXX")"
trap 'rm -rf "$TMP"' EXIT INT TERM

if [ -n "${RE_PLAY_VERSION:-}" ]; then
    TAG="$RE_PLAY_VERSION"
else
    printf 'Checking latest RE-Play release (%s)...\n' "$REPO"
    fetch "https://api.github.com/repos/$REPO/releases/latest" "$TMP/release.json"
    TAG="$(sed -n 's/.*"tag_name"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$TMP/release.json" | head -n 1)"
    [ -n "$TAG" ] || die "could not determine latest release tag from GitHub"
fi

VER="${TAG#v}"
ZIP_NAME="RE-Play-${VER}-${SYS}.zip"
BASE_URL="https://github.com/$REPO/releases/download/$TAG"

printf 'Downloading %s (%s)...\n' "$ZIP_NAME" "$TAG"
fetch "$BASE_URL/$ZIP_NAME" "$TMP/$ZIP_NAME"
fetch "$BASE_URL/SHA256SUMS" "$TMP/SHA256SUMS"

printf 'Verifying SHA-256 checksum...\n'
verify_sha256 "$TMP/$ZIP_NAME" "$TMP/SHA256SUMS"

extract_zip "$TMP/$ZIP_NAME" "$TMP/out"
DIR="$TMP/out/RE-Play-${VER}-${SYS}"
if [ -f "$DIR/install.sh" ]; then
    SCRIPT="$DIR/install.sh"
elif [ -f "$DIR/Install RE-Play.command" ]; then
    SCRIPT="$DIR/Install RE-Play.command"
else
    die "installer script not found inside $ZIP_NAME"
fi

chmod +x "$SCRIPT"
if [ ! -t 0 ] && [ -r /dev/tty ]; then
    sh "$SCRIPT" "$@" </dev/tty
else
    sh "$SCRIPT" "$@"
fi
