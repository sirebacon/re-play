#!/bin/sh
# Makes the checkout of Parasite Eve PC that RE-Play's plugin is built against
# (khasinski/parasite-eve-pc 0.18, the first release with the Mod Kit #426 and Import Add-ons #410,
# plus HD pictures for models in texture memory, the weapon shot hook, a mod's own BP prices and the actor light
# hook, from sirebacon/parasite-eve-pc feat/actor-light-hook-0.18, which is feat/bp-price-scale-0.18 and one commit;
# that is feat/weapon-shot-0.18 and one more, and that is feat/hd-models-0.18 and one more).
#   plugin/tools/pe_kit_checkout.sh <folder>
set -eu
dest=${1:?usage: pe_kit_checkout.sh <folder>}
repo=${PE_REPO:-https://github.com/sirebacon/parasite-eve-pc.git}
kit=${PE_KIT:-b0dc3baeb823ad54528fff44f5b00bda27690901}   # feat/actor-light-hook-0.18: feat/bp-price-scale-0.18 + a mod's own lights on an actor
git init -q "$dest"
cd "$dest"
git fetch -q --depth 1 "$repo" "$kit"
git checkout -q --detach FETCH_HEAD
git submodule update -q --init --depth 1 third_party/psyz
git -C third_party/psyz submodule update -q --init --depth 1 external/SDL
