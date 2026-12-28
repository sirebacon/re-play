#!/bin/sh
# Installs RE-Play into Parasite Eve PC on Linux and macOS. The files it copies sit beside it.
#   install.sh [--game <folder>] [--discs <folder>] [--yes]
#     --game   the folder Parasite Eve PC is in (asked for otherwise)
#     --discs  the folder your Resident Evil 2 disc image is in (asked for otherwise)
#     --yes    answers yes to the question about native mods, and asks nothing
set -eu

here=$(cd "$(dirname "$0")" && pwd)
game= discs= yes=
while [ $# -gt 0 ]; do
    case $1 in
        --game) game=${2:?--game needs a folder}; shift 2 ;;
        --discs) discs=${2:?--discs needs a folder}; shift 2 ;;
        --yes) yes=1; shift ;;
        *) echo "usage: install.sh [--game <folder>] [--discs <folder>] [--yes]" >&2; exit 2 ;;
    esac
done

if [ "$(uname)" = Darwin ]; then plugin=re_play.dylib; else plugin=re_play.so; fi

finish() {      # the window a double-click opened stays until it is read
    [ -n "$yes" ] || [ ! -t 0 ] || { printf '\nPress Enter to close. '; read -r _ || :; }
    exit "$1"
}
fail() { printf '\nNot installed: %s\n' "$1" >&2; finish 1; }

# A folder as typed, or as a terminal writes one dropped on it: in quotes, or with \ before spaces
ask_folder() {
    printf '%s\n> ' "$1" >&2
    IFS= read -r answer || answer=
    answer=$(printf '%s' "$answer" | sed -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//' -e "s/^'\(.*\)'\$/\1/" -e 's/^"\(.*\)"$/\1/')
    [ -e "$answer" ] || answer=$(printf '%s' "$answer" | sed 's/\\\(.\)/\1/g')
    printf '%s' "$answer"
}

# The game's program in a folder, or nothing
program() {
    for f in "$1/parasite-eve-pc" "$1/Parasite Eve.app/Contents/MacOS/Parasite Eve"; do
        [ ! -f "$f" ] || { printf '%s' "$f"; return; }
    done
}

# The processor a Linux program or library is for, from its ELF header; nothing for any other file
processor() {
    [ "$(od -An -tx1 -N4 "$1" | tr -d ' \n')" = 7f454c46 ] || return 0
    case $(od -An -tx1 -j18 -N2 "$1" | tr -d ' \n') in
        3e00) echo x86-64 ;;
        b700) echo arm64 ;;
        *) echo "another processor" ;;
    esac
}

echo "RE-Play: Resident Evil 2 in Parasite Eve PC"
echo
for f in "$plugin" resident-evil.pemod VERSION; do
    [ -f "$here/$f" ] || fail "$f isn't beside this installer. Unpack the whole zip first."
done
version=$(cat "$here/VERSION")
case $version in
    ''|*[!A-Za-z0-9._-]*) fail "Invalid VERSION. Unpack the whole zip again." ;;
esac
[ "${#version}" -lt 63 ] || fail "Invalid VERSION. Unpack the whole zip again."
if pgrep -x parasite-eve-pc >/dev/null 2>&1 || pgrep -x "Parasite Eve" >/dev/null 2>&1; then
    fail "Parasite Eve is running. Close it and run this again."
fi

# ---- the game ----
if [ -z "$game" ]; then
    for d in "$here" "$here/.."; do
        [ -n "$game" ] || [ -z "$(program "$d")" ] || game=$d
    done
fi
[ -n "$game" ] || [ -n "$yes" ] || game=$(ask_folder "Drop the folder Parasite Eve PC is in here, then press Enter.")
[ -n "$game" ] || fail "no game folder was given."
case $game in *.app|*.app/) game=$(dirname "$game") ;; esac       # the application itself was dropped
[ ! -f "$game" ] || game=$(dirname "$game")                       # its program was
exe=$(program "$game")
[ -n "$exe" ] || fail "Parasite Eve PC isn't in \"$game\"."
game=$(cd "$game" && pwd)
# The game loads only a plugin for its own processor, whatever the computer's
if [ "$(uname)" != Darwin ]; then
    ours=$(processor "$here/$plugin") theirs=$(processor "$exe")
    if [ -n "$ours" ] && [ -n "$theirs" ] && [ "$ours" != "$theirs" ]; then
        case $theirs in
            x86-64) fail "this RE-Play is for $ours, and your game is for x86-64. Download the zip that ends in -linux." ;;
            arm64) fail "this RE-Play is for $ours, and your game is for arm64. Download the zip that ends in -linux-arm64." ;;
            *) fail "there is no RE-Play for your game's processor yet." ;;
        esac
    fi
fi
# Its own name for the switch below: a game without it can't load RE-Play
LC_ALL=C grep -q "Allow native mods" "$exe" ||
    fail "this version of Parasite Eve PC can't load RE-Play. It needs 0.18 or newer."

# ---- its settings folder, found as the game finds it (docs/MODS.md in the game) ----
if [ -n "${PE_CONFIG_HOME:-}" ]; then data=$PE_CONFIG_HOME
elif [ -d "$game/userdata" ] || [ -f "$game/portable.txt" ]; then data=$game/userdata
elif [ "$(uname)" = Darwin ]; then data="$HOME/Library/Application Support/Parasite Eve"
else data=${XDG_CONFIG_HOME:-$HOME/.config}/parasite-eve
fi

record=$data/mods/.installed/sirebacon__re-play.ver
mkdir -p "$data/mods/.installed" "$data/import" || fail "can't write to \"$data\"."
# Prepare both files before replacing either. A partial update must never report the old version.
for f in "$plugin" resident-evil.pemod; do
    [ ! -d "$data/mods/$f" ] && [ ! -d "$data/mods/$f.new" ] || fail "Expected a file at $data/mods/$f."
    cp "$here/$f" "$data/mods/$f.new" || fail "can't write to \"$data/mods\"."
done
[ ! -d "$record.new" ] || fail "Expected a version file at $record.new."
printf 'v%s\n' "$version" > "$record.new" || fail "can't write the version record."
rm -f "$record" || fail "can't replace the version record."
for f in "$plugin" resident-evil.pemod; do
    mv -f "$data/mods/$f.new" "$data/mods/$f" || fail "can't write to \"$data/mods\"."
done
mv -f "$record.new" "$record" || fail "can't save the version record."
echo "Installed in $data/mods"

# ---- the game's switches ----
ini=$data/pe_mods.ini
set_on() {
    [ -f "$ini" ] || : > "$ini"
    awk -v key="$1" '
        { i = match($0, /=[^=]*$/); if (i && substr($0, 1, i - 1) == key) { if (!done) print key "=1"; done = 1; next } print }
        END { if (!done) print key "=1" }' "$ini" > "$ini.new" && mv -f "$ini.new" "$ini"
}
is_on() { [ -f "$ini" ] && tr -d '\r' < "$ini" | grep -qxF "$1=1"; }
switches=on
if ! is_on "mods.native" || ! is_on "Manage mods/All mods"; then
    if [ -z "$yes" ]; then
        echo
        echo "RE-Play is a native mod: a program that can do anything on your computer. The game loads"
        echo "native mods only if you allow them, and that allows every one in its mods folder."
        printf 'Turn on "All mods" and "Allow native mods" now? [y/N] '
        read -r answer || answer=
        case $answer in [yY]*) ;; *) switches= ;; esac
    fi
    [ -z "$switches" ] || { set_on "Manage mods/All mods"; set_on "mods.native"; }
fi

# ---- the disc ----
if [ -z "$discs" ] && [ -z "$yes" ]; then
    echo
    discs=$(ask_folder "Drop the folder with your Resident Evil 2 disc image here, then press Enter.
(Or press Enter to choose it in the game later.)")
fi
if [ -n "$discs" ]; then
    [ ! -f "$discs" ] || discs=$(dirname "$discs")
    if [ -d "$discs" ]; then
        discs=$(cd "$discs" && pwd)
        list=$data/import/folders.txt
        if [ ! -f "$list" ] || ! tr -d '\r' < "$list" | sed 's|/*$||' | grep -qxF "$discs"; then
            printf '%s\n' "$discs" >> "$list"
        fi
        echo "Added $discs"
    else
        echo "\"$discs\" isn't a folder: choose it in the game instead."
        discs=
    fi
fi

echo
echo "Done. In the game:"
n=1
if [ -z "$switches" ]; then
    echo " $n. Press F1, open Manage mods, turn on All mods and Allow native mods, and restart."; n=$((n + 1))
fi
if [ -n "$discs" ]; then echo " $n. Press F1, open Import, and wait for the scan to finish."
else echo " $n. Press F1, open Import, choose Add a folder, and wait for the scan to finish."; fi
echo " $((n + 1)). Load a save or start a game, then F1 > Play imported games > Start."
finish 0
