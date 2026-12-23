# Notices

No game data is included. The add-on reads the player's own discs.

RE-Play's own code is under the MIT License (`LICENSE`). The parts below keep their own terms.

**Written by** sirebacon and the Parasite Eve PC project (https://github.com/khasinski/parasite-eve-pc).

**bio2-ds** (https://github.com/MeganGrass/bio2-ds) by MeganGrass, a decompilation of Resident Evil 2
Dual Shock. MeganGrass gave permission for the project to use it as a whole. Among what it uses: the voice tables
(`src/pe_src_re2/world/pe_re2_voice_tables.inc`), and the enemies' life values, moves, sounds and forms
(`src/pe_src_re2/pe_src_re2_enemies.c`). Thank you, Megan!

**Adapted (tables and layouts ported, with these notices):**

- [biohazard-utils](https://github.com/biorand/biohazard-utils) (MIT, Copyright (c) 2022-2023 Ted John):
  script instruction sizes and signatures (`Bio2ConstantTable.cs`, `Bio3ConstantTable.cs`,
  `OpcodeV2.cs`), item names, message codes (`Room/Msg.cs`), and the model, animation and room layouts
  (`Rbj.cs`, `Edd1.cs`, `Emr.cs`, `Md2.cs`, `Rdt1.cs`, `Rdt2.cs`).
- [BioRand](https://github.com/biorand/classic) (MIT, Copyright (c) 2022-2026 Ted John): how weapons
  are composed onto players (emdui, `TimExtensions.WithWeaponTexture`), RE1 weapon numbers
  (`re1NpcHelper.cs`), RE2 weapon slots, room and door data used to check names.

MIT License: Permission is hereby granted, free of charge, to any person obtaining a copy of this
software and associated documentation files (the "Software"), to deal in the Software without
restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute,
sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to
do so, subject to the following conditions: The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software. THE SOFTWARE IS PROVIDED "AS IS", WITHOUT
WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS
BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**The native plugin (`plugin/`)** is RE-Play's runtime and Parasite Eve adapter, moved out of the Parasite
Eve PC repository:

- RE-Play's runtime, adapter and RE2 enemy habits: sirebacon, with Claude (Anthropic) and Codex (OpenAI) as
  coding assistants.
- The imported-enemy engine its enemy rules grew from (`mods/pe_enemy_import` in Parasite Eve PC: the enemy
  packs, the fight picker, imported enemies joining a battle): FeverDreams420.
- The Parasite Eve PC project and its maintainer, Chris Hasinski (khasinski): the game's mod host, the
  native plugin loader and kit services the plugin runs on, `pe_crowd.h`, and the import library the
  plugin compiles in from the game's own sources (not copied here).
- RE2's numbers in the runtime and the enemy rules (`plugin/runtime/pe_re2_decomp.h`, `pe_re_enemy_rules.c`,
  `plugin/enemy/*_re2.c`, the effects, the save screen): read from MeganGrass's **bio2-ds** decompilation
  of Resident Evil 2 Dual Shock, used with MeganGrass's permission for the project as a whole. The values and
  tables are used; its routines are not copied.
- The plugin calls the game's own SDL (zlib License, Sam Lantinga) through SDL's dynamic API, and builds
  PsyZ's GPU packet setters (`decomp/src/libgpu/prim.c`) from the game's sources.

**Consulted (no code taken):** the reevengi notes and tools (Patrice Mandin) on Resident Evil room,
model and archive files.

**Tests** run the add-on in wasm-micro-runtime (WAMR, Bytecode Alliance; Apache License 2.0 with LLVM
exceptions). CMake downloads it; it is not part of this repository.
