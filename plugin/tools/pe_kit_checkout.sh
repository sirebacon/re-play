#!/bin/sh
# Makes the checkout of Parasite Eve PC that RE-Play's plugin is built against. Until the kit pull requests
# (K1 to K9, khasinski/parasite-eve-pc#413 to #423) are merged into the game, that is their integration branch
# on sirebacon's fork, at the commit pinned here; then it becomes the game's release.
#   plugin/tools/pe_kit_checkout.sh <folder>
set -eu
dest=${1:?usage: pe_kit_checkout.sh <folder>}
repo=${PE_REPO:-https://github.com/sirebacon/parasite-eve-pc.git}
kit=${PE_KIT:-3f8f34f6f834686d0306382f58a8aceea5486429}   # re-play/kit-integration
git init -q "$dest"
cd "$dest"
git fetch -q --depth 1 "$repo" "$kit"
git checkout -q --detach FETCH_HEAD
git submodule update -q --init --depth 1 third_party/psyz
git -C third_party/psyz submodule update -q --init --depth 1 external/SDL
