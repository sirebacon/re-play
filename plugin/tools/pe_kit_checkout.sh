#!/bin/sh
# Makes the checkout of Parasite Eve PC that RE-Play's plugin is built against
# (khasinski/parasite-eve-pc 0.18, the first release with the Mod Kit #426 and Import Add-ons #410,
# plus HD pictures for models in texture memory and the weapon shot hook, from sirebacon/parasite-eve-pc
# feat/weapon-shot-0.18, which is feat/hd-models-0.18 and one commit).
#   plugin/tools/pe_kit_checkout.sh <folder>
set -eu
dest=${1:?usage: pe_kit_checkout.sh <folder>}
repo=${PE_REPO:-https://github.com/sirebacon/parasite-eve-pc.git}
kit=${PE_KIT:-4a1a3dc78bceec3e9ebc4a1c848e7dcde4cfe996}   # feat/weapon-shot-0.18: 0.18 + model HD pictures + the weapon shot hook
git init -q "$dest"
cd "$dest"
git fetch -q --depth 1 "$repo" "$kit"
git checkout -q --detach FETCH_HEAD
git submodule update -q --init --depth 1 third_party/psyz
git -C third_party/psyz submodule update -q --init --depth 1 external/SDL
