#!/bin/sh
# Makes the checkout of Parasite Eve PC that RE-Play's plugin is built against
# (khasinski/parasite-eve-pc 0.18, the first release with the Mod Kit #426 and Import Add-ons #410).
#   plugin/tools/pe_kit_checkout.sh <folder>
set -eu
dest=${1:?usage: pe_kit_checkout.sh <folder>}
repo=${PE_REPO:-https://github.com/khasinski/parasite-eve-pc.git}
kit=${PE_KIT:-4b8167073b3cc30dec8208cd3dd763a6c0e7a18e}   # khasinski/parasite-eve-pc 0.18
git init -q "$dest"
cd "$dest"
git fetch -q --depth 1 "$repo" "$kit"
git checkout -q --detach FETCH_HEAD
git submodule update -q --init --depth 1 third_party/psyz
git -C third_party/psyz submodule update -q --init --depth 1 external/SDL
