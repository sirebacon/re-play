#!/bin/sh
# Makes the checkout of Parasite Eve PC that RE-Play's plugin is built against. Until the kit pull requests
# (K1 to K6b, khasinski/parasite-eve-pc#413 to #420) are merged into the game, that is their integration branch
# on sirebacon's fork, at the commit pinned here; then it becomes the game's release.
#   plugin/tools/pe_kit_checkout.sh <folder>
set -eu
dest=${1:?usage: pe_kit_checkout.sh <folder>}
repo=${PE_REPO:-https://github.com/sirebacon/parasite-eve-pc.git}
kit=${PE_KIT:-990f7ee04d18b54b2c456fcd46de7a342d286bc2}   # re-play/kit-integration
git init -q "$dest"
cd "$dest"
git fetch -q --depth 1 "$repo" "$kit"
git checkout -q --detach FETCH_HEAD
git submodule update -q --init --depth 1 third_party/psyz
git -C third_party/psyz submodule update -q --init --depth 1 external/SDL
