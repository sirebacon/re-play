#!/usr/bin/env python3
"""Systemic RE-Play vs Bio2-DS (RE2 DualShock decompilation) full gameplay audit.

Scans two scopes in Bio2/prog and cross-references every routine against
RE-Play's production C/H sources:

  1. Enemies (EM10.C - EM3F.C):
     - Player damage (Pl_life_down), grab/mash holds (Gacha_ch), poison (Set_poison)
     - Limb / body-part detachment (PARTS_BOMB_FREE_WORK, Be_flg part hiding)
     - Fire / burn / weapon-specific reactions (Fire_cnt, Fire_die_ck, Burn_cnt, Wep_no, Damage_flg)
     - Enemy births / spawns (Set_child, Em25_Set_child, EM_SET)
     - Wall / ceiling / height movement (wall/ceil routines, Cdir_x/Cdir_z tilts)
     - Controller vibration / wall-hit impact (Pad_vib_*)
     - Sound IDs (Snd_se_enem), ESP/blood VFX (Esp_call, Dm_eff_blood), player state overrides

  2. Core Gameplay Subsystems:
     - stages  : STAGE1.C-STAGE7.C, ST_SUB00/01/02/04.C (room setpieces, bosses, puzzles)
     - objects : OBA.C, OMA.C, OM.C, SCE_AT.C (pushables, interactables, AOT triggers)
     - diedemo : DIEDEMO.C, DIESPR.C (enemy-specific kill cutscenes)
     - weapons : PL_WEP.C, PL_WEP2.C (all 20 weapons, ballistics, recoil, reloads)
     - doors   : DOOR.C, DOOR_EX.C (door transitions & special doors)
     - esp     : ESP.C, ESP_R.C (VFX engine, poison/fire/explosion effects)
     - player  : PLAYER.C, STATUS.C, MIZU_SYS.C (player movement/damage, inventory/status, water)

Usage:
    python3 plugin/tools/audit/re_play_bio2_audit.py \
        --bio2 "/path/to/Bio2/prog" \
        [--scope all|enemies|subsystems] \
        [--enemy EM28] \
        [--subsystem objects] \
        [--csv out.csv] \
        [--md out.md]
"""

from __future__ import annotations

import argparse
import csv
import os
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple

ENEMY_NAMES: Dict[str, str] = {
    "EM10": "Zombie (0x10-0x1F)",
    "EM20": "Dog (0x20)",
    "EM21": "Crow (0x21)",
    "EM22": "Licker (0x22)",
    "EM23": "Alligator (0x23)",
    "EM24": "Evolved Licker (0x24)",
    "EM25": "Giant Spider (0x25)",
    "EM26": "Small Spider (0x26)",
    "EM27": "G Young (0x27)",
    "EM28": "Adult G (0x28)",
    "EM29": "Cockroach (0x29)",
    "EM2A": "Mr. X / Tyrant (0x2A)",
    "EM2B": "Super Tyrant (0x2B)",
    "EM2C": "Zombie Arms / Wall (0x2C)",
    "EM2D": "Ben / NPC (0x2D)",
    "EM2E": "Ivy / Poison Ivy (0x2E/0x39)",
    "EM2F": "Vine (0x2F)",
    "EM30": "G First Form (0x30)",
    "EM31": "G Second Form (0x31)",
    "EM33": "G Third Form (0x33)",
    "EM34": "G Fourth Form (0x34)",
    "EM36": "G Fifth / Last Form (0x36)",
    "EM37": "G Arms (0x37)",
    "EM3A": "Giant Moth (0x3A)",
    "EM3B": "Moth Larvae (0x3B)",
    "EM3E": "Sherry / NPC (0x3E)",
    "EM3F": "NPC / Ada / Other (0x3F)",
}

NPC_IDS: Set[str] = {"EM2D", "EM3E", "EM3F"}

SUBSYSTEM_SPECS: Dict[str, Tuple[str, List[str]]] = {
    "stages": (
        "Stages & Room Setpieces",
        ["STAGE1.C", "STAGE2.C", "STAGE3.C", "STAGE4.C", "STAGE5.C", "STAGE6.C", "STAGE7.C",
         "ST_SUB00.C", "ST_SUB01.C", "ST_SUB02.C", "ST_SUB04.C"],
    ),
    "objects": (
        "Objects, Pushables & AOT Triggers",
        ["OBA.C", "OMA.C", "OM.C", "SCE_AT.C"],
    ),
    "diedemo": (
        "Death Demos & Kill Cutscenes",
        ["DIEDEMO.C", "DIESPR.C"],
    ),
    "weapons": (
        "Weapons & Ballistics",
        ["PL_WEP.C", "PL_WEP2.C"],
    ),
    "doors": (
        "Doors & Transitions",
        ["DOOR.C", "DOOR_EX.C"],
    ),
    "esp": (
        "ESP Visual Effects & Projectiles",
        ["ESP.C", "ESP_R.C"],
    ),
    "player": (
        "Player, Status & Water",
        ["PLAYER.C", "STATUS.C", "MIZU_SYS.C"],
    ),
}

FUNC_HEADER_RE = re.compile(
    r"(?m)^(?:static\s+)?(?:(?:const|unsigned|signed|register)\s+)*"
    r"(?:[A-Za-z_][A-Za-z0-9_]*\s*\*?\s+)?"
    r"([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*\)\s*\n?\s*\{"
)

C_KEYWORDS: Set[str] = {
    "if", "for", "while", "switch", "else", "do", "return", "sizeof", "case", "default",
    "void", "int", "char", "short", "long", "unsigned", "signed", "static", "const",
    "struct", "union", "enum", "typedef", "extern", "register", "volatile", "break",
    "continue", "goto", "auto", "inline", "main",
}


@dataclass
class RoutineInfo:
    group_id: str
    file_name: str
    name: str
    line: int
    category: str
    pl_life_down: List[str] = field(default_factory=list)
    gacha_calls: int = 0
    poison_calls: List[str] = field(default_factory=list)
    sound_ids: List[str] = field(default_factory=list)
    esp_calls: int = 0
    blood_calls: int = 0
    sets_player_routine: bool = False
    # Deeper mechanic flags
    has_limb_loss: bool = False
    has_fire_acid: bool = False
    has_weapon_react: bool = False
    has_spawn: bool = False
    has_wall_ceil: bool = False
    has_pad_vib: bool = False
    cited_in: List[str] = field(default_factory=list)

    @property
    def is_combat_critical(self) -> bool:
        return bool(self.pl_life_down or self.gacha_calls or self.poison_calls)

    @property
    def cited(self) -> bool:
        return len(self.cited_in) > 0

    @property
    def mechanic_tags(self) -> List[str]:
        tags: List[str] = []
        if self.pl_life_down:
            tags.append("dmg")
        if self.gacha_calls:
            tags.append("hold")
        if self.poison_calls:
            tags.append("poison")
        if self.has_limb_loss:
            tags.append("limb")
        if self.has_fire_acid:
            tags.append("fire/burn")
        if self.has_weapon_react:
            tags.append("wep-react")
        if self.has_spawn:
            tags.append("spawn")
        if self.has_wall_ceil:
            tags.append("wall/ceil")
        if self.has_pad_vib:
            tags.append("pad-vib")
        return tags


@dataclass
class GroupSummary:
    group_id: str
    name: str
    kind: str  # "enemy" or "subsystem"
    files: List[str] = field(default_factory=list)
    routines: List[RoutineInfo] = field(default_factory=list)
    sound_ids: Set[str] = field(default_factory=set)
    esp_total: int = 0
    blood_total: int = 0
    replay_files: Set[str] = field(default_factory=set)


def strip_c_comments(text: str) -> str:
    def repl(match: re.Match[str]) -> str:
        s = match.group(0)
        return "\n" * s.count("\n")

    return re.sub(r"//[^\n]*|/\*.*?\*/", repl, text, flags=re.S)


def extract_balanced_body(text: str, open_brace_idx: int) -> str:
    depth = 0
    i = open_brace_idx
    n = len(text)
    in_str = False
    in_chr = False
    while i < n:
        ch = text[i]
        if in_str:
            if ch == "\\":
                i += 2
                continue
            if ch == '"':
                in_str = False
        elif in_chr:
            if ch == "\\":
                i += 2
                continue
            if ch == "'":
                in_chr = False
        else:
            if ch == '"':
                in_str = True
            elif ch == "'":
                in_chr = True
            elif ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0:
                    return text[open_brace_idx : i + 1]
        i += 1
    return text[open_brace_idx:]


def classify_routine(name: str, has_dmg: bool, has_gacha: bool, has_poison: bool) -> str:
    low = name.lower()
    if has_gacha or "catch" in low or "neck" in low or "hold" in low or "bite" in low:
        return "hold/grab"
    if has_poison or "poison" in low or "gas" in low or "spit" in low:
        return "poison/ranged"
    if has_dmg or "atck" in low or "attack" in low or "atk" in low or "jump" in low:
        return "attack"
    if "die" in low or "dead" in low or "death" in low:
        return "death"
    if "dm" in low or "damage" in low or "yoro" in low:
        return "damage-react"
    if "sce" in low or "demo" in low or "init" in low:
        return "scene/init"
    if "mv" in low or "move" in low or "walk" in low or "wait" in low:
        return "move/ai"
    return "helper"


def extract_call_args(body: str, func_name: str) -> List[str]:
    results: List[str] = []
    pattern = re.compile(r"\b" + re.escape(func_name) + r"\s*\(")
    for m in pattern.finditer(body):
        start = m.end()
        depth = 1
        i = start
        n = len(body)
        while i < n and depth > 0:
            if body[i] == "(":
                depth += 1
            elif body[i] == ")":
                depth -= 1
            i += 1
        arg = re.sub(r"\s+", " ", body[start : i - 1]).strip()
        results.append(arg)
    return results


def parse_bio2_file(path: Path, group_id: str) -> List[RoutineInfo]:
    raw = path.read_bytes().decode("utf-8", errors="replace").replace("\r\n", "\n")
    clean = strip_c_comments(raw)
    routines: List[RoutineInfo] = []

    for m in FUNC_HEADER_RE.finditer(clean):
        fn_name = m.group(1)
        if fn_name in C_KEYWORDS:
            continue
        brace_idx = m.end() - 1
        line_no = clean.count("\n", 0, m.start()) + 1
        body = extract_balanced_body(clean, brace_idx)

        pl_dmg = extract_call_args(body, "Pl_life_down")
        gacha = len(re.findall(r"\bGacha_ch\s*\(", body))
        poison = extract_call_args(body, "Set_poison")
        snd_args = extract_call_args(body, "Snd_se_enem")
        snd_ids: List[str] = []
        for a in snd_args:
            first = a.split(",")[0].strip()
            if first:
                snd_ids.append(first)
        esp_cnt = len(re.findall(r"\bEsp_call[0-9A-Za-z_]*\s*\(", body))
        blood_cnt = len(re.findall(r"\bDm_eff_blood\s*\(", body))
        sets_pl_r0 = bool(re.search(r"(?:pPl->|G\.Player\.)Routine_0\s*=", body))

        # Deeper mechanic detectors
        has_limb = bool(
            re.search(
                r"\bPARTS_BOMB_FREE_WORK\b|pP_ptr->Be_flg\s*&=\s*~|Parts_bom|Parts_down|"
                r"(?:pParts|Parts)\[[^\]]+\]\.Be_flg\s*&=",
                body,
            )
            or re.search(r"(?:arm|leg|head|wing|neck).*?(?:off|cut|bom|drop|break)", fn_name, re.I)
        )
        has_fire = bool(
            re.search(r"\b(?:Fire_cnt|Fire_die_ck|Burn_cnt|Flame_tbl|Fire_light_flg|fire_ofs_tbl)\b", body)
            or re.search(r"(?:fire|burn|acid|flame)", fn_name, re.I)
        )
        has_wep = bool(
            re.search(r"\b(?:Wep_no|Wep_blood_tbl|Equip_no)\b|Damage_flg\s*&", body)
        )
        has_spawn = bool(
            re.search(r"\b(?:Em25_Set_child|Set_child|Em_set_flg|EM_SET)\b", body)
            or re.search(r"child|birth|spawn|hatch", fn_name, re.I)
        )
        has_wall_ceil = bool(
            re.search(r"wall|ceil|tenjo|ledge|climb", fn_name, re.I)
            or re.search(r"Cdir_x\s*=\s*(?:0x400|0x800|-0x400|1024|2048)", body)
        )
        has_pad_vib = bool(re.search(r"\bPad_vib_(?:set0|set1|fade_set)\b", body))

        cat = classify_routine(fn_name, bool(pl_dmg), bool(gacha), bool(poison))
        routines.append(
            RoutineInfo(
                group_id=group_id,
                file_name=path.name,
                name=fn_name,
                line=line_no,
                category=cat,
                pl_life_down=pl_dmg,
                gacha_calls=gacha,
                poison_calls=poison,
                sound_ids=sorted(set(snd_ids)),
                esp_calls=esp_cnt,
                blood_calls=blood_cnt,
                sets_player_routine=sets_pl_r0,
                has_limb_loss=has_limb,
                has_fire_acid=has_fire,
                has_weapon_react=has_wep,
                has_spawn=has_spawn,
                has_wall_ceil=has_wall_ceil,
                has_pad_vib=has_pad_vib,
            )
        )
    return routines


def scan_replay_citations(replay_root: Path) -> Tuple[Dict[str, Set[str]], Dict[str, Set[str]]]:
    """Scan RE-Play production C/H files for all identifier citations and Bio2 .C file citations."""
    plugin_dir = replay_root / "plugin"
    if not plugin_dir.is_dir():
        raise FileNotFoundError(f"RE-Play plugin directory not found: {plugin_dir}")

    fn_citations: Dict[str, Set[str]] = {}
    file_citations: Dict[str, Set[str]] = {}

    for ext in ("*.c", "*.h"):
        for p in plugin_dir.rglob(ext):
            rel = p.relative_to(replay_root).as_posix()
            if "/tests/" in rel or "/tools/" in rel or "/build/" in rel:
                continue
            txt = p.read_text(encoding="utf-8", errors="replace")
            for tok in set(re.findall(r"\b[A-Za-z_][A-Za-z0-9_]{3,}\b", txt)):
                low = tok.lower()
                if low not in C_KEYWORDS:
                    fn_citations.setdefault(low, set()).add(rel)
            for fname in set(re.findall(r"\b([A-Z0-9_]+\.C)\b", txt)):
                file_citations.setdefault(fname.upper(), set()).add(rel)

    return fn_citations, file_citations


def run_enemy_audit(
    bio2_dir: Path,
    fn_citations: Dict[str, Set[str]],
    file_citations: Dict[str, Set[str]],
    enemy_filter: Optional[str] = None,
) -> List[GroupSummary]:
    by_enemy: Dict[str, List[Path]] = {}
    for p in sorted(bio2_dir.glob("EM[0-9A-F][0-9A-F]*.C")):
        m = re.match(r"^(EM[0-9A-F]{2})", p.name.upper())
        if not m:
            continue
        eid = m.group(1)
        if enemy_filter:
            want = enemy_filter.upper().replace("0X", "EM")
            if not want.startswith("EM"):
                want = "EM" + want
            if eid != want:
                continue
        by_enemy.setdefault(eid, []).append(p)

    summaries: List[GroupSummary] = []
    for eid in sorted(by_enemy.keys()):
        s = GroupSummary(
            group_id=eid,
            name=ENEMY_NAMES.get(eid, eid),
            kind="enemy",
            files=[p.name for p in by_enemy[eid]],
        )
        for p in by_enemy[eid]:
            s.replay_files.update(file_citations.get(p.name.upper(), set()))
            routines = parse_bio2_file(p, eid)
            for r in routines:
                hits = fn_citations.get(r.name.lower(), set())
                r.cited_in = sorted(hits)
                s.replay_files.update(hits)
                s.sound_ids.update(r.sound_ids)
                s.esp_total += r.esp_calls
                s.blood_total += r.blood_calls
            s.routines.extend(routines)
        summaries.append(s)
    return summaries


def run_subsystem_audit(
    bio2_dir: Path,
    fn_citations: Dict[str, Set[str]],
    file_citations: Dict[str, Set[str]],
    subsystem_filter: Optional[str] = None,
) -> List[GroupSummary]:
    summaries: List[GroupSummary] = []
    for key, (label, filenames) in SUBSYSTEM_SPECS.items():
        if subsystem_filter and subsystem_filter.lower() != key:
            continue
        paths = [bio2_dir / fn for fn in filenames if (bio2_dir / fn).is_file()]
        if not paths:
            continue
        s = GroupSummary(
            group_id=key,
            name=label,
            kind="subsystem",
            files=[p.name for p in paths],
        )
        for p in paths:
            s.replay_files.update(file_citations.get(p.name.upper(), set()))
            routines = parse_bio2_file(p, key)
            for r in routines:
                hits = fn_citations.get(r.name.lower(), set())
                r.cited_in = sorted(hits)
                s.replay_files.update(hits)
                s.sound_ids.update(r.sound_ids)
                s.esp_total += r.esp_calls
                s.blood_total += r.blood_calls
            s.routines.extend(routines)
        summaries.append(s)
    return summaries


def write_csv(groups: List[GroupSummary], out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow([
            "kind",
            "group_id",
            "group_name",
            "bio2_file",
            "line",
            "routine",
            "category",
            "combat_critical",
            "cited_in_replay",
            "mechanics",
            "pl_life_down",
            "gacha_calls",
            "set_poison",
            "sound_ids",
            "esp_calls",
            "blood_calls",
            "sets_player_routine",
            "replay_files",
        ])
        for g in groups:
            for r in g.routines:
                w.writerow([
                    g.kind,
                    g.group_id,
                    g.name,
                    r.file_name,
                    r.line,
                    r.name,
                    r.category,
                    "yes" if r.is_combat_critical else "no",
                    "yes" if r.cited else "no",
                    " ".join(r.mechanic_tags),
                    " | ".join(r.pl_life_down),
                    r.gacha_calls,
                    " | ".join(r.poison_calls),
                    " ".join(r.sound_ids),
                    r.esp_calls,
                    r.blood_calls,
                    "yes" if r.sets_player_routine else "no",
                    " ".join(r.cited_in),
                ])


def format_markdown(enemies: List[GroupSummary], subsystems: List[GroupSummary], bio2_dir: Path) -> str:
    lines: List[str] = []
    lines.append("# Bio2-DS Systemic Gameplay & Enemy Audit")
    lines.append("")
    lines.append(
        "Auto-generated by `plugin/tools/audit/re_play_bio2_audit.py` against "
        f"`{bio2_dir.name}` and RE-Play's production C/H sources."
    )
    lines.append("")

    if enemies:
        combat = [e for e in enemies if e.group_id not in NPC_IDS]
        total_funcs = sum(len(e.routines) for e in combat)
        total_crit = sum(sum(1 for r in e.routines if r.is_combat_critical) for e in combat)
        cited_crit = sum(sum(1 for r in e.routines if r.is_combat_critical and r.cited) for e in combat)
        limb_e = [e.group_id for e in combat if any(r.has_limb_loss for r in e.routines)]
        fire_e = [e.group_id for e in combat if any(r.has_fire_acid for r in e.routines)]
        spawn_e = [e.group_id for e in combat if any(r.has_spawn for r in e.routines)]
        wall_e = [e.group_id for e in combat if any(r.has_wall_ceil for r in e.routines)]
        vib_e = [e.group_id for e in combat if any(r.has_pad_vib for r in e.routines)]

        lines.append("## 1. Enemy Coverage Overview (24 Combat Enemies, excluding NPCs)")
        lines.append("")
        lines.append(f"- **Enemy routines scanned**: {total_funcs} across {sum(len(e.files) for e in combat)} `EM*.C` files")
        lines.append(f"- **Combat-critical routines** (`Pl_life_down`, `Gacha_ch`, `Set_poison`): **{cited_crit}/{total_crit}** directly cited")
        lines.append(f"- **Enemies with limb/parts detachment**: {len(limb_e)} ({', '.join(f'`{x}`' for x in limb_e)})")
        lines.append(f"- **Enemies with fire/burn/acid reactions**: {len(fire_e)} ({', '.join(f'`{x}`' for x in fire_e)})")
        lines.append(f"- **Enemies with child spawns/births**: {len(spawn_e)} ({', '.join(f'`{x}`' for x in spawn_e)})")
        lines.append(f"- **Enemies with wall/ceiling/ledge logic**: {len(wall_e)} ({', '.join(f'`{x}`' for x in wall_e)})")
        lines.append(f"- **Enemies with pad-vibration/impact hooks**: {len(vib_e)} ({', '.join(f'`{x}`' for x in vib_e)})")
        lines.append("")

        lines.append("### Per-Enemy Mechanic Matrix")
        lines.append("")
        lines.append("| ID | Enemy | Rtn | Cited | Crit | Uncit | Limb | Fire | Wep | Spawn | Wall | Vib | SE | ESP |")
        lines.append("| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
        for e in enemies:
            crit = [r for r in e.routines if r.is_combat_critical]
            uncit = [r for r in crit if not r.cited]
            cited = sum(1 for r in e.routines if r.cited)
            c_limb = sum(1 for r in e.routines if r.has_limb_loss)
            c_fire = sum(1 for r in e.routines if r.has_fire_acid)
            c_wep = sum(1 for r in e.routines if r.has_weapon_react)
            c_spn = sum(1 for r in e.routines if r.has_spawn)
            c_wall = sum(1 for r in e.routines if r.has_wall_ceil)
            c_vib = sum(1 for r in e.routines if r.has_pad_vib)
            tag = " *(NPC)*" if e.group_id in NPC_IDS else ""
            lines.append(
                f"| `{e.group_id}` | {e.name}{tag} | {len(e.routines)} | {cited} | "
                f"{len(crit)-len(uncit)}/{len(crit)} | **{len(uncit)}** | "
                f"{c_limb or '—'} | {c_fire or '—'} | {c_wep or '—'} | {c_spn or '—'} | "
                f"{c_wall or '—'} | {c_vib or '—'} | {len(e.sound_ids)} | {e.esp_total} |"
            )

        lines.append("")
        lines.append("### Uncited Combat-Critical Enemy Routines (`Pl_life_down` / `Gacha_ch` / `Set_poison`)")
        lines.append("")
        lines.append("| Enemy | File:Line | Routine | Mechanics | `Pl_life_down` | `Gacha_ch` | `Set_poison` |")
        lines.append("| --- | --- | --- | --- | --- | ---: | --- |")
        for e in combat:
            for r in e.routines:
                if r.is_combat_critical and not r.cited:
                    dmg = "; ".join(f"`{x}`" for x in r.pl_life_down) if r.pl_life_down else "—"
                    poi = "; ".join(f"`{x}`" for x in r.poison_calls) if r.poison_calls else "—"
                    tags = ", ".join(r.mechanic_tags)
                    lines.append(
                        f"| `{e.group_id}` {e.name} | `{r.file_name}:{r.line}` | `{r.name}` | {tags} | {dmg} | {r.gacha_calls} | {poi} |"
                    )

        lines.append("")
        lines.append("### Uncited Deep-Mechanic Enemy Routines (Limb / Fire / Spawn / Wall / Pad-Vib)")
        lines.append("")
        lines.append("| Enemy | File:Line | Routine | Mechanics |")
        lines.append("| --- | --- | --- | --- |")
        deep_count = 0
        for e in combat:
            for r in e.routines:
                if not r.cited and not r.is_combat_critical and (
                    r.has_limb_loss or r.has_fire_acid or r.has_spawn or r.has_wall_ceil or r.has_pad_vib
                ):
                    deep_count += 1
                    tags = ", ".join(t for t in r.mechanic_tags if t != "wep-react")
                    lines.append(f"| `{e.group_id}` {e.name} | `{r.file_name}:{r.line}` | `{r.name}` | {tags} |")
        if deep_count == 0:
            lines.append("| — | — | None | — |")

    if subsystems:
        lines.append("")
        lines.append("## 2. Core Gameplay Subsystems (`STAGE*`, `OBA/OMA/OM/SCE_AT`, `DIEDEMO`, `PL_WEP`, `DOOR`, `ESP`, `PLAYER/STATUS/MIZU`)")
        lines.append("")
        lines.append("| Subsystem | Bio2 Files | Routines | Cited Routines | Bio2 File Cited In RE-Play | Sample RE-Play Files |")
        lines.append("| --- | ---: | ---: | ---: | ---: | --- |")
        for s in subsystems:
            cited_r = sum(1 for r in s.routines if r.cited)
            sample_rf = ", ".join(f"`{os.path.basename(f)}`" for f in sorted(s.replay_files)[:4]) or "—"
            lines.append(
                f"| **{s.name}** (`{s.group_id}`) | {len(s.files)} | {len(s.routines)} | "
                f"{cited_r}/{len(s.routines)} | {len(s.replay_files)} files | {sample_rf} |"
            )

        for s in subsystems:
            lines.append("")
            lines.append(f"### Subsystem: {s.name} (`{s.group_id}`)")
            lines.append("")
            lines.append("| File | Routines | Cited | Uncited High-Signal Routines (first 15) |")
            lines.append("| --- | ---: | ---: | --- |")
            by_file: Dict[str, List[RoutineInfo]] = {}
            for r in s.routines:
                by_file.setdefault(r.file_name, []).append(r)
            for fname in s.files:
                rlist = by_file.get(fname, [])
                cited_n = sum(1 for r in rlist if r.cited)
                uncited = [r.name for r in rlist if not r.cited]
                preview = ", ".join(f"`{x}`" for x in uncited[:15])
                if len(uncited) > 15:
                    preview += f" *(+{len(uncited) - 15} more)*"
                if not preview:
                    preview = "*(all cited)*"
                lines.append(f"| `{fname}` | {len(rlist)} | {cited_n} | {preview} |")

    lines.append("")
    return "\n".join(lines)


def print_summary(enemies: List[GroupSummary], subsystems: List[GroupSummary]) -> None:
    if enemies:
        print("=== ENEMIES (EM10-EM3F) ===")
        print(f"{'ID':<5} {'Enemy':<26} {'Rtn':>4} {'Cit':>4} {'Crit':>7} {'Unc':>3} {'Lmb':>3} {'Fir':>3} {'Wep':>3} {'Spn':>3} {'Wal':>3} {'Vib':>3} {'SE':>3}")
        print("-" * 82)
        for e in enemies:
            crit = [r for r in e.routines if r.is_combat_critical]
            unc = [r for r in crit if not r.cited]
            cit = sum(1 for r in e.routines if r.cited)
            lmb = sum(1 for r in e.routines if r.has_limb_loss)
            fir = sum(1 for r in e.routines if r.has_fire_acid)
            wep = sum(1 for r in e.routines if r.has_weapon_react)
            spn = sum(1 for r in e.routines if r.has_spawn)
            wal = sum(1 for r in e.routines if r.has_wall_ceil)
            vib = sum(1 for r in e.routines if r.has_pad_vib)
            print(
                f"{e.group_id:<5} {e.name[:26]:<26} {len(e.routines):>4} {cit:>4} "
                f"{len(crit)-len(unc):>3}/{len(crit):<3} {len(unc):>3} "
                f"{lmb:>3} {fir:>3} {wep:>3} {spn:>3} {wal:>3} {vib:>3} {len(e.sound_ids):>3}"
            )

    if subsystems:
        print("\n=== CORE SUBSYSTEMS ===")
        print(f"{'Key':<10} {'Subsystem':<34} {'Files':>5} {'Rtn':>4} {'Cit':>5} {'RE-Play Files':>13}")
        print("-" * 76)
        for s in subsystems:
            cit = sum(1 for r in s.routines if r.cited)
            print(
                f"{s.group_id:<10} {s.name[:34]:<34} {len(s.files):>5} {len(s.routines):>4} "
                f"{cit:>5} {len(s.replay_files):>13}"
            )


def main(argv: Optional[List[str]] = None) -> int:
    default_replay = Path(__file__).resolve().parents[3]
    ap = argparse.ArgumentParser(description="Systemic RE-Play vs Bio2-DS gameplay & enemy audit")
    ap.add_argument("--bio2", required=True, type=Path, help="Path to Bio2/prog directory")
    ap.add_argument("--replay", default=default_replay, type=Path, help="Path to re-play repo root")
    ap.add_argument("--scope", choices=["all", "enemies", "subsystems"], default="all")
    ap.add_argument("--enemy", default=None, help="Filter to one enemy (e.g. EM28 or 0x28)")
    ap.add_argument("--subsystem", default=None, choices=sorted(SUBSYSTEM_SPECS.keys()), help="Filter to one subsystem")
    ap.add_argument("--csv", type=Path, default=None, help="Write full per-routine CSV")
    ap.add_argument("--md", type=Path, default=None, help="Write Markdown audit report")
    args = ap.parse_args(argv)

    fn_citations, file_citations = scan_replay_citations(args.replay)

    enemies: List[GroupSummary] = []
    subsystems: List[GroupSummary] = []

    if args.scope in ("all", "enemies") and not args.subsystem:
        enemies = run_enemy_audit(args.bio2, fn_citations, file_citations, args.enemy)
    if args.scope in ("all", "subsystems") and not args.enemy:
        subsystems = run_subsystem_audit(args.bio2, fn_citations, file_citations, args.subsystem)

    print_summary(enemies, subsystems)

    if args.csv:
        write_csv(enemies + subsystems, args.csv)
        print(f"\nWrote CSV: {args.csv}")
    if args.md:
        args.md.parent.mkdir(parents=True, exist_ok=True)
        args.md.write_text(format_markdown(enemies, subsystems, args.bio2), encoding="utf-8")
        print(f"Wrote Markdown: {args.md}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
