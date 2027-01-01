#!/usr/bin/env python3
"""Systemic RE-Play vs Bio2-DS (RE2 DualShock decompilation) gameplay & enemy audit.

Designed both as a full coverage auditor and as an AI compute-reduction tool:
instead of making an AI read 3,000-line Bio2 C files and grep 54,000 lines of
RE-Play to orient itself, use `--brief <target>` or `--next` to generate a
compact, self-contained task packet with exact function bodies, RE-Play files,
and CTest commands.

Examples:
    # Full summary + Markdown report
    python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "/path/to/Bio2/prog" --md plugin/docs/BIO2_SYSTEMIC_AUDIT.md

    # Compact AI task packet for one enemy, subsystem, or exact routine
    python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "/path/to/Bio2/prog" --brief EM24
    python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "/path/to/Bio2/prog" --brief EM24:Em24_mv0a
    python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "/path/to/Bio2/prog" --brief objects

    # Top-N highest-impact remaining gaps with ready-to-run --brief commands
    python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "/path/to/Bio2/prog" --next 5

    # Initialize or sync the triaged status ledger
    python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 "/path/to/Bio2/prog" --init-ledger
"""

from __future__ import annotations

import argparse
import csv
import fnmatch
import json
import os
import re
import sys
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Set, Tuple

from re_play_chunks import blank, our_sources
from re_play_compare import audit_numbers, compare
import re_play_gaps as gaps
import re_play_settings as settings
import re_play_proof as proof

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
    "EM2C": "Giant Hand, 6-03 scene (0x2C)",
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
        ["STAGE1.C", "STAGE2.C", "STAGE3.C", "STAGE4.C", "STAGE5.C", "STAGE6.C", "STAGE7.C"],
    ),
    "menus": (
        "Menus, Map, Files, Item Box & Text",
        ["ST_SUB00.C", "ST_SUB01.C", "ST_SUB02.C", "ST_SUB04.C", "CONFIG.C", "MOJIDISP.C", "SELECT.C", "MEM_CARD.C"],
    ),
    "bodies": (
        "Bodies, Moves, Shapes, Shadows & Lights",
        ["EM_SUB.C", "EM_SUB2.C", "EM_SET.C", "JOINT.C", "SABUN.C", "MD_SUB.C", "SUB.C"],
    ),
    "system": (
        "Main Loop, Camera Cuts, Fades & Pad",
        ["MAIN.C", "PAD.C", "TRANS.C", "POLY_SUB.C", "PSP.C", "CD.C", "MONITOR.C", "PC_SYS.C"],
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
    "scripts": (
        "Script VM & Opcodes",
        ["SCE0.C", "SCE1.C", "SCE2.C"],
    ),
    "partners": (
        "Partners & NPCs (Ada / Sherry)",
        ["SPL.C", "SPL_AUTO.C", "SPL_SCE.C", "SPL_SP.C"],
    ),
    "collision": (
        "Collision, Floors & Pathfinding",
        ["SCA.C", "ROOT_CK.C"],
    ),
    "audio": (
        "Sound, BGM & Voice",
        ["SND.C"],
    ),
    "flow": (
        "Game Flow, Endings & Events",
        ["GAME.C", "ROOM.C", "TITLE.C", "OPENING.C", "ENDING.C", "RESULT.C", "MOVIE.C", "PC_EVENT.C", "LINE_SCR.C"],
    ),
}

# Recommended CTest regexes per enemy/subsystem so an AI verifies fast without guessing.
CTEST_HINTS: Dict[str, List[str]] = {
    "EM10": ["enemy-grip", "enemy-damage", "re-battle"],
    "EM20": ["enemy-beasts", "re-battle"],
    "EM21": ["enemy-grip", "re-battle"],
    "EM22": ["enemy-perch", "enemy-damage", "re-battle"],
    "EM23": ["enemy-beasts", "re-battle"],
    "EM24": ["enemy-perch", "enemy-damage", "re-battle"],
    "EM25": ["enemy-perch", "enemy-damage", "re-battle"],
    "EM26": ["enemy-beasts", "re-battle"],
    "EM27": ["enemy-grip", "re-battle"],
    "EM28": ["enemy-g23", "re-battle"],
    "EM29": ["enemy-grip", "re-battle"],
    "EM2A": ["enemy-stage", "re-battle"],
    "EM2B": ["enemy-stage", "re-blast", "re-battle"],
    "EM2E": ["enemy-grip", "enemy-damage", "re-battle"],
    "EM2F": ["enemy-damage", "re-battle"],
    "EM30": ["enemy-stage", "re-shape", "re-battle"],
    "EM31": ["enemy-g23", "re-shape", "re-battle"],
    "EM33": ["enemy-g23", "re-shape", "re-battle"],
    "EM34": ["enemy-perch", "re-shape", "re-battle"],
    "EM36": ["enemy-stage", "re-shape", "re-battle"],
    "EM37": ["enemy-arm", "re-battle"],
    "EM3A": ["enemy-grip", "enemy-perch", "re-battle"],
    "EM3B": ["enemy-beasts", "re-battle"],
    "stages": ["re-session-events", "re-session-scripts", "re-story"],
    "objects": ["re-session-objects", "re-solid", "re-session-world"],
    "diedemo": ["re-diedemo", "re-session-actors", "re-battle"],
    "weapons": ["re-area", "re-walls", "re-shot", "re-weapon-names"],
    "doors": ["re-session-world", "re-session-events", "re-audio"],
    "esp": ["re-esp", "re-session-scripts"],
    "player": ["re-session-actors", "re-inv", "re-recovery", "re-solid"],
    "scripts": ["re-session-scripts", "re-session-events", "re-session-actors"],
    "partners": ["re-session-actors", "re-solid", "re-session-world"],
    "collision": ["re-walls", "re-solid", "re-session-world", "re-area"],
    "audio": ["re-audio", "re-session-events", "re-story"],
    "menus": ["re-menu", "re-map", "re-inv"],
    "bodies": ["re-shape", "re-session-actors"],
    "system": ["re-session-events", "re-session-world"],
    "flow": ["re-title", "re-results", "re-rank", "re-rewards", "re-session-world", "re-session-events"],
}

# Looked at by a tool of its own rather than here.
COVERED_BY_OTHERS: Set[str] = set()

VALID_STATUSES: Set[str] = {"todo", "invented", "done", "covered", "na", "psx-only", "bonus-mode"}

# Files / routine patterns that are PSX hardware loaders, PSX status-screen UI, or bonus modes
# rather than core RE2 gameplay logic. Still scanned and reported, but separated from real gameplay gaps.
# A whole file is skipped only with the reason here, which the report prints: what a file is called isn't one.
SKIPPED_FILES: Dict[str, Tuple[str, str]] = {
    "DOOR_EX.C": ("bonus-mode", "Extreme Battle's own doors and clear screen (SYS_EX_BATTLE)"),
    "STAGE6.C": ("bonus-mode", "Extreme Battle's opening message, started by GAME.C only under SYS_EX_BATTLE"),
    "SELECT.C": ("bonus-mode", "Extreme Battle's choice of character, started by Title_game_init only under SYS_EX_BATTLE"),
    "CD.C": ("psx-hw", "reading the disc"),
    "MONITOR.C": ("psx-hw", "the console's task switcher"),
    "PC_SYS.C": ("psx-hw", "the PC build's files and memory"),
    "TRANS.C": ("psx-hw", "handing polygons to the console's GPU"),
    "POLY_SUB.C": ("psx-hw", "handing polygons to the console's GPU"),
}
SKIPPED_FILES.update({f"STAGE{n}.C": ("psx-hw", "one table of the stage's enemies") for n in (1, 2, 3, 4, 5, 7)})
PSX_HW_NAME_RE = re.compile(
    r"(?:^Pix_|_load\d*$|_trans$|_tim_|_ft4_|_snd_trans$|_snd_load$|_texture_load$|"
    r"_model_init$|_model_set$|^Pl_model_set$|^Plw[0-9a-f]{2}_init$|^pl_w[0-9a-f]{2}_t2_init$|"
    r"^Non_init$|^Weapon_cls$|^Init_W_Tool$|^W_Tool$|^Ob_test_load2$|"
    r"^St_pltex_operation$|^St_disp_name$|^St_fade_out_|^St_exit$|^Check_cursol_distance$|"
    r"^Die_spr_load$|^Die_snd_trans$|^Door_main$|^pl_tim_load$)",
    re.I,
)


def detect_boilerplate(file_name: str, routine_name: str) -> str:
    upper_file = file_name.upper()
    if upper_file in SKIPPED_FILES:
        return SKIPPED_FILES[upper_file][0]
    if PSX_HW_NAME_RE.search(routine_name):
        return "psx-hw"
    return ""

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
class LedgerEntry:
    group_id: str
    routine: str
    status: str  # one of VALID_STATUSES; invented = it works, on numbers that are not RE2's
    note: str = ""


@dataclass
class RoutineInfo:
    group_id: str
    file_name: str
    name: str
    line: int
    end_line: int
    category: str
    pl_life_down: List[str] = field(default_factory=list)
    gacha_calls: int = 0
    poison_calls: List[str] = field(default_factory=list)
    sound_ids: List[str] = field(default_factory=list)
    esp_calls: int = 0
    blood_calls: int = 0
    sets_player_routine: bool = False
    has_limb_loss: bool = False
    has_fire_acid: bool = False
    has_weapon_react: bool = False
    has_spawn: bool = False
    has_wall_ceil: bool = False
    has_pad_vib: bool = False
    cited_in: List[str] = field(default_factory=list)
    ledger_status: str = ""
    ledger_note: str = ""
    boilerplate: str = ""

    @property
    def is_combat_critical(self) -> bool:
        return bool(self.pl_life_down or self.gacha_calls or self.poison_calls)

    @property
    def cited(self) -> bool:
        return len(self.cited_in) > 0

    @property
    def is_boilerplate(self) -> bool:
        return bool(self.boilerplate) or self.ledger_status in ("psx-only", "bonus-mode")

    @property
    def resolved(self) -> bool:
        if self.ledger_status in ("todo", "invented"):   # somebody looked: a comment that names it doesn't make it done
            return False
        return self.cited or self.ledger_status in ("done", "covered", "na", "psx-only", "bonus-mode")

    @property
    def is_open_gameplay(self) -> bool:
        return not self.resolved and not self.is_boilerplate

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

    @property
    def priority_score(self) -> int:
        score = 0
        if self.pl_life_down:
            score += 100
        if self.gacha_calls:
            score += 90
        if self.poison_calls:
            score += 80
        if self.has_spawn:
            score += 40
        if self.has_wall_ceil:
            score += 35
        if self.has_limb_loss:
            score += 30
        if self.has_fire_acid:
            score += 25
        if self.has_pad_vib:
            score += 10
        if self.category in ("attack", "hold/grab", "poison/ranged"):
            score += 35
        elif self.category in ("death", "damage-react"):
            score += 30
        elif self.category == "move/ai":
            score += 20
        elif self.category == "helper":
            score += 10
        if self.esp_calls:
            score += 8
        if self.sound_ids:
            score += 5
        if self.ledger_status in ("todo", "invented"):
            score += 20
        return score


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


def extract_balanced_body(text: str, open_brace_idx: int) -> Tuple[str, int]:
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
                    return text[open_brace_idx : i + 1], i + 1
        i += 1
    return text[open_brace_idx:], n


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


# Every routine's body as parsed, by (file, name): who calls whom (re_play_gaps.Web).
BODIES: Dict[Tuple[str, str], str] = {}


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
        body, end_idx = extract_balanced_body(clean, brace_idx)
        end_line = clean.count("\n", 0, end_idx) + 1
        BODIES[(path.name, fn_name)] = body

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
        has_wep = bool(re.search(r"\b(?:Wep_no|Wep_blood_tbl|Equip_no)\b|Damage_flg\s*&", body))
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
                end_line=end_line,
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
                boilerplate=detect_boilerplate(path.name, fn_name),
            )
        )
    return routines


def load_ledger(path: Optional[Path]) -> Dict[Tuple[str, str], LedgerEntry]:
    entries: Dict[Tuple[str, str], LedgerEntry] = {}
    if not path or not path.is_file():
        return entries
    for raw in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        parts = raw.split("\t")
        if len(parts) < 3:
            continue
        gid, rtn, status = parts[0].strip(), parts[1].strip(), parts[2].strip().lower()
        note = parts[3].strip() if len(parts) >= 4 else ""
        if status in VALID_STATUSES:
            entries[(gid.upper(), rtn.lower())] = LedgerEntry(gid, rtn, status, note)
    return entries


def write_ledger_file(path: Path, entries: Dict[Tuple[str, str], LedgerEntry]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    out = [
        "# RE-Play vs Bio2-DS triage ledger (tab-separated: group_id, routine, status, note)",
        "# Valid statuses: todo | invented | done | covered | na | psx-only | bonus-mode",
        "# invented: built and working, but on numbers that are not RE2's. It stays open whatever comments name it.",
        "# Edit statuses as routines are verified or implemented; --init-ledger preserves existing rows.",
    ]
    groups = list(dict.fromkeys(gid for gid, _ in entries))      # rows stay where they are; a new one goes last in its group
    for key in sorted(entries, key=lambda k: groups.index(k[0])):
        ent = entries[key]
        out.append(f"{ent.group_id}\t{ent.routine}\t{ent.status}\t{ent.note}")
    path.write_text("\n".join(out) + "\n", encoding="utf-8")


def save_ledger(path: Path, existing: Dict[Tuple[str, str], LedgerEntry], enemies: List[GroupSummary]) -> int:
    """Write/update ledger with any untracked uncited combat-critical enemy routines."""
    added = 0
    merged = dict(existing)
    for e in enemies:
        if e.group_id in NPC_IDS:
            continue
        for r in e.routines:
            if r.is_combat_critical and not r.cited:
                key = (e.group_id.upper(), r.name.lower())
                if key not in merged:
                    hooks = []
                    if r.pl_life_down:
                        hooks.append("Pl_life_down(" + "; ".join(r.pl_life_down) + ")")
                    if r.gacha_calls:
                        hooks.append(f"Gacha_ch x{r.gacha_calls}")
                    if r.poison_calls:
                        hooks.append("Set_poison(" + "; ".join(r.poison_calls) + ")")
                    merged[key] = LedgerEntry(
                        e.group_id, r.name, "todo", f"{r.file_name}:{r.line} " + ", ".join(hooks)
                    )
                    added += 1
    write_ledger_file(path, merged)
    return added


def triage_ledger(path: Path, existing: Dict[Tuple[str, str], LedgerEntry], target: str, status: str, note: str) -> None:
    if ":" not in target:
        raise ValueError("--triage target must be <group>:<routine> (e.g. objects:Oba_ck_only)")
    gid, rtn = target.split(":", 1)
    triage_ledger_many(path, existing, gid, [rtn], status, note)


def triage_ledger_many(
    path: Path, existing: Dict[Tuple[str, str], LedgerEntry], gid: str, routines: List[str], status: str, note: str
) -> None:
    st = status.strip().lower()
    if st not in VALID_STATUSES:
        raise ValueError(f"Invalid status '{status}'. Choose from: {', '.join(sorted(VALID_STATUSES))}")
    merged = dict(existing)
    clean_note = note.strip()
    for rtn in routines:
        merged[(gid.upper(), rtn.lower())] = LedgerEntry(gid, rtn, st, clean_note)
    write_ledger_file(path, merged)


def refuse_unproven(gid: str, routines: List[str], status: str, note: str, root: Path) -> None:
    """Nothing is marked as built on somebody's word: a test, or who saw it where (re_play_proof.py)."""
    if status.strip().lower() not in proof.BUILT:
        return
    bare = proof.unproven([(gid, r, note) for r in routines], root)
    if bare:
        sys.exit(f"Nothing shows {', '.join(bare[:6])}{' ...' if len(bare) > 6 else ''} working. Name the routine in a test of "
                 "it, or say in the note where it was seen: \"seen: <room, what>\". Nothing was recorded.")


def apply_ledger(groups: List[GroupSummary], ledger: Dict[Tuple[str, str], LedgerEntry]) -> None:
    for g in groups:
        for r in g.routines:
            ent = ledger.get((g.group_id.upper(), r.name.lower()))
            if ent:
                r.ledger_status = ent.status
                r.ledger_note = ent.note


# The names our code itself uses (not its comments): a routine of RE2's named only in comments is a claim, not a port.
CODE_NAMES: Set[str] = set()


def scan_replay_citations(replay_root: Path) -> Tuple[Dict[str, Set[str]], Dict[str, Set[str]]]:
    CODE_NAMES.clear()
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
            # A name in a string (a table of RE2's names, a log line) isn't code that does it, nor a note on code.
            said = blank(txt, strings_only=True)
            code = blank(txt)
            for tok in set(re.findall(r"\b[A-Za-z_][A-Za-z0-9_]{3,}\b", said)):
                low = tok.lower()
                if low not in C_KEYWORDS:
                    fn_citations.setdefault(low, set()).add(rel)
            for tok in set(re.findall(r"\b[A-Za-z_][A-Za-z0-9_]{3,}\b", code)):
                CODE_NAMES.add(tok.lower())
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


def read_bio2_snippet(bio2_dir: Path, file_name: str, start_line: int, end_line: int, max_lines: int) -> str:
    p = bio2_dir / file_name
    if not p.is_file():
        return "// (source file not found)"
    lines = p.read_bytes().decode("utf-8", errors="replace").replace("\r\n", "\n").splitlines()
    lo = max(0, start_line - 1)
    hi = min(len(lines), end_line)
    truncated = False
    if hi - lo > max_lines:
        hi = lo + max_lines
        truncated = True
    out = [f"{i + 1:4d}: {lines[i]}" for i in range(lo, hi)]
    if truncated:
        out.append(f"      // ... truncated ({end_line - start_line + 1 - max_lines} more lines; read {file_name}:{hi + 1}-{end_line})")
    return "\n".join(out)


def find_group(group_key: str, enemies: List[GroupSummary], subsystems: List[GroupSummary]) -> GroupSummary:
    norm_enemy = group_key.upper().replace("0X", "EM")
    if re.fullmatch(r"[0-9A-F]{2}", norm_enemy):
        norm_enemy = "EM" + norm_enemy
    for g in enemies:
        if g.group_id.upper() == norm_enemy:
            return g
    for g in subsystems:
        if g.group_id.lower() == group_key.lower():
            return g
    raise ValueError(
        f"Unknown target '{group_key}'. Use an enemy (e.g. EM24, 0x24) or subsystem ({', '.join(SUBSYSTEM_SPECS)})."
    )


def print_list_group(
    group_key: str, enemies: List[GroupSummary], subsystems: List[GroupSummary], include_boilerplate: bool
) -> None:
    group = find_group(group_key, enemies, subsystems)
    gp_total = [r for r in group.routines if not r.is_boilerplate]
    gp_open = [r for r in gp_total if not r.resolved]
    bp = [r for r in group.routines if r.is_boilerplate and not r.cited]
    gp_done = len(gp_total) - len(gp_open)
    pct = (100 * gp_done) // max(1, len(gp_total))
    print(f"=== {group.group_id} — {group.name} ===")
    print(f"Gameplay parity: {gp_done}/{len(gp_total)} ({pct}%) | Open gameplay: {len(gp_open)} | Boilerplate skipped: {len(bp)}")
    rows = [r for r in group.routines if not r.resolved and (include_boilerplate or not r.is_boilerplate)]
    rows.sort(key=lambda r: (r.is_boilerplate, -r.priority_score, r.file_name, r.line))
    if not rows:
        print("  (no open routines)")
        return
    print(f"{'Score':>5} {'File:Line':<18} {'Routine':<28} {'Category':<14} {'Tags / Boilerplate'}")
    print("-" * 86)
    for r in rows:
        tag = f"[{r.boilerplate}]" if r.boilerplate else ", ".join(r.mechanic_tags)
        print(f"{r.priority_score:>5} {f'{r.file_name}:{r.line}':<18} {r.name:<28} {r.category:<14} {tag}")


def extract_header_signatures(
    replay_root: Path, replay_files: List[str], max_headers: int = 3, max_lines: int = 35
) -> List[Tuple[str, str]]:
    """Extract compact public enums, structs, #defines, and prototypes from the top matching RE-Play headers."""
    candidates: List[str] = []
    seen: Set[str] = set()
    for rel in replay_files:
        hrel = rel[:-2] + ".h" if rel.endswith(".c") else rel
        if not hrel.endswith(".h") or hrel in seen:
            continue
        if (replay_root / hrel).is_file():
            seen.add(hrel)
            candidates.append(hrel)

    def header_rank(rel: str) -> Tuple[int, str]:
        if "/compat/" in rel:
            return (3, rel)
        if rel.endswith("_re2.h"):
            return (0, rel)
        if "/enemy/" in rel or "/runtime/" in rel or "/host-pe1/" in rel:
            return (1, rel)
        return (2, rel)

    candidates.sort(key=header_rank)
    out: List[Tuple[str, str]] = []
    for hrel in candidates[:max_headers]:
        raw = (replay_root / hrel).read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")
        clean = strip_c_comments(raw)
        kept: List[str] = []
        in_block = False
        for line in clean.splitlines():
            s = line.strip()
            if not s or s.startswith("#ifndef ") or s.startswith("#define PE_") and s.endswith("_H") or s == "#endif" or s.startswith("#include "):
                continue
            if in_block:
                kept.append(line.rstrip())
                if "}" in s and ";" in s:
                    in_block = False
            elif s.startswith(("typedef ", "enum ", "struct ", "#define ", "extern ")) or (
                "(" in s and s.endswith(";") and not s.startswith("static ")
            ):
                kept.append(line.rstrip())
                if "{" in s and not ("}" in s and ";" in s):
                    in_block = True
            if len(kept) >= max_lines:
                kept.append(f"// ... truncated (read {hrel} for full declarations)")
                break
        if kept:
            out.append((hrel, "\n".join(kept)))
    return out


def find_decomp_matches(decomp_root: Optional[Path], routine_names: List[str]) -> List[str]:
    if not decomp_root or not decomp_root.is_dir():
        return []
    hits: List[str] = []
    seen: Set[str] = set()
    needles = [re.sub(r"[^a-z0-9]", "", n.lower()) for n in routine_names if len(n) >= 5]
    if not needles:
        return []
    for disc in ("disc1", "disc2"):
        src_dir = decomp_root / disc / "src"
        if not src_dir.is_dir():
            continue
        for p in sorted(src_dir.glob("*.c")):
            stem = re.sub(r"[^a-z0-9]", "", p.stem.lower())
            if any(nd in stem or stem in nd for nd in needles if len(nd) >= 6):
                rel = f"{disc}/src/{p.name}"
                if rel not in seen:
                    seen.add(rel)
                    hits.append(rel)
                    if len(hits) >= 12:
                        return hits
    return hits


def generate_brief(
    target: str,
    bio2_dir: Path,
    enemies: List[GroupSummary],
    subsystems: List[GroupSummary],
    max_funcs: int,
    max_lines: int,
    include_boilerplate: bool = False,
    replay_root: Optional[Path] = None,
    decomp_root: Optional[Path] = None,
) -> str:
    """Generate a compact, self-contained AI task packet for a target (e.g. EM24, EM24:Em24_mv0a, objects)."""
    group_key = target
    routine_filter: Optional[str] = None
    if ":" in target:
        group_key, routine_filter = target.split(":", 1)

    group = find_group(group_key, enemies, subsystems)

    lines: List[str] = []
    lines.append(f"# AI Task Packet: `{group.group_id}` — {group.name}")
    if routine_filter:
        lines.append(f"- **Focused routine**: `{routine_filter}`")
    lines.append(f"- **Bio2 source files**: {', '.join(f'`{f}`' for f in group.files)}")
    cited_n = sum(1 for r in group.routines if r.cited)
    gp_all = [r for r in group.routines if not r.is_boilerplate]
    gp_open = [r for r in gp_all if not r.resolved]
    bp_n = sum(1 for r in group.routines if r.is_boilerplate and not r.cited)
    open_crit = [r for r in group.routines if r.is_combat_critical and not r.resolved]
    lines.append(
        f"- **Coverage**: {cited_n}/{len(group.routines)} raw cited | "
        f"**{len(gp_all) - len(gp_open)}/{len(gp_all)}** gameplay resolved ({len(gp_open)} open, {bp_n} boilerplate skipped) | "
        f"**{len(open_crit)}** open combat-critical"
    )

    # Existing RE-Play files to edit (saves grep turns)
    rf = sorted(group.replay_files)
    lines.append(f"- **RE-Play files already touching `{group.group_id}` ({len(rf)})**:")
    for f in rf[:10]:
        lines.append(f"  - `{f}`")
    if len(rf) > 10:
        lines.append(f"  - *(+{len(rf) - 10} more)*")

    # CTest command
    tests = CTEST_HINTS.get(group.group_id, ["re-battle"])
    regex = "|".join(tests + ["re-game-names"])
    lines.append(f"- **Verify fast**: `plugin/tools/audit/verify.sh {group.group_id}` (runs `^({regex})$`)")
    lines.append("- **Guardrails**: Keep shared code game-neutral (`*_re2.c` for RE2-specific logic), cite RE2 routine names in comments, and add a focused unit test.")
    if decomp_root and decomp_root.is_dir():
        d_hits = find_decomp_matches(decomp_root, [r.name for r in group.routines if not r.resolved][:15])
        if d_hits:
            lines.append(f"- **DualShock US decomp cross-refs** (`{decomp_root}`): " + ", ".join(f"`{h}`" for h in d_hits[:8]))
    lines.append("")

    if replay_root is not None:
        hdrs = extract_header_signatures(replay_root, rf)
        if hdrs:
            lines.append("## RE-Play Header Signatures (exact structs, enums, prototypes)")
            lines.append("")
            for hrel, body in hdrs:
                lines.append(f"### `{hrel}`")
                lines.append("```c")
                lines.append(body)
                lines.append("```")
                lines.append("")

    # Select routines to extract
    selected: List[RoutineInfo] = []
    if routine_filter:
        selected = [r for r in group.routines if r.name.lower() == routine_filter.lower()]
        if not selected:
            selected = [r for r in group.routines if routine_filter.lower() in r.name.lower()]
    else:
        unresolved = [r for r in group.routines if not r.resolved and (include_boilerplate or not r.is_boilerplate)]
        unresolved.sort(key=lambda r: (-r.priority_score, r.file_name, r.line))
        if len(unresolved) > max_funcs:
            lines.append(f"## All Open Gameplay Routines ({len(unresolved)} total; top {max_funcs} extracted below)")
            lines.append(", ".join(f"`{r.name}`" for r in unresolved[:30]) + (f" *(+{len(unresolved) - 30} more)*" if len(unresolved) > 30 else ""))
            lines.append("")
        selected = unresolved[:max_funcs]

    if not selected:
        lines.append("All routines matching this filter are already cited or resolved in the status ledger.")
        return "\n".join(lines) + "\n"

    lines.append(f"## Extracted Bio2 Routines ({len(selected)} shown)")
    lines.append("")
    for r in selected:
        tags = ", ".join(r.mechanic_tags) if r.mechanic_tags else r.category
        status = f" [{r.ledger_status}]" if r.ledger_status else ""
        lines.append(f"### `{r.name}` (`{r.file_name}:{r.line}-{r.end_line}` — {tags}){status}")
        if r.pl_life_down:
            lines.append(f"- `Pl_life_down`: {', '.join(f'`{x}`' for x in r.pl_life_down)}")
        if r.gacha_calls:
            lines.append(f"- `Gacha_ch`: ×{r.gacha_calls}")
        if r.poison_calls:
            lines.append(f"- `Set_poison`: {', '.join(f'`{x}`' for x in r.poison_calls)}")
        if r.sound_ids:
            lines.append(f"- `Snd_se_enem`: {', '.join(f'`{x}`' for x in r.sound_ids)}")
        if r.ledger_note:
            lines.append(f"- Ledger note: {r.ledger_note}")
        lines.append("```c")
        lines.append(read_bio2_snippet(bio2_dir, r.file_name, r.line, r.end_line, max_lines))
        lines.append("```")
        lines.append("")

    return "\n".join(lines)


def unscanned_files(bio2_dir: Path) -> List[str]:
    """RE2's source files that no enemy and no subsystem looks at: there should be none."""
    listed = {f.upper() for _, files in SUBSYSTEM_SPECS.values() for f in files} | {f.upper() for f in COVERED_BY_OTHERS}
    return sorted(p.name for p in bio2_dir.glob("*.C") if not re.match(r"EM[0-9A-F]{2}", p.name, re.I) and p.name.upper() not in listed)


VAGUE_ROWS = 2                  # two rows on one note is already a note given to many (it was 4: PLAN 36)
VAGUE_KNOWN = Path(__file__).resolve().parent / "vague_known.txt"
VAGUE_HEAD = ("# Routines outside the fights ticked off by a note many share, which nobody has looked at one by one\n"
              "# (refresh.sh outside), group:routine. Take a row out by reading RE2's routine and giving it a note of its\n"
              "# own, or by calling it todo. Never add one.\n")


def vague_rows(subsystems: List[GroupSummary], replay_plugin: Path) -> List[RoutineInfo]:
    """Rows outside the fights that say a routine is built on a note given to many at once, where neither our code nor
    a test names the routine: nobody looked at that one by itself (SPL_SP.C's were ticked off so, and weren't built)."""
    shared: Dict[Tuple[str, str], int] = {}
    built = [r for s in subsystems for r in s.routines if r.ledger_status in proof.BUILT]
    for r in built:
        shared[(r.group_id, r.ledger_note)] = shared.get((r.group_id, r.ledger_note), 0) + 1
    tests = {t.lower() for t in proof.tested(replay_plugin)}
    return [r for r in built if shared[(r.group_id, r.ledger_note)] >= VAGUE_ROWS and not r.cited
            and r.name.lower() not in tests and not proof.SEEN.search(r.ledger_note)]


def outside_report(subsystems: List[GroupSummary], bio2_dir: Path, replay_plugin: Path,
                   enemies: Optional[List[GroupSummary]] = None) -> str:
    """Everything outside the fights that isn't shown to be built, and what RE2 calls from ours that nobody looked at."""
    out: List[str] = []
    missed = unscanned_files(bio2_dir)
    out.append(f"RE2 files nothing looks at: {', '.join(missed) or 'none'}")
    todo = [r for s in subsystems for r in s.routines if r.ledger_status in ("todo", "invented")]
    out.append(f"\nKnown and not built: {len(todo)}")
    out += [f"  {r.group_id}:{r.name}  {r.ledger_note}" for r in todo]
    opened = [r for s in subsystems for r in s.routines if r.is_open_gameplay and r not in todo]
    out.append(f"\nNot looked at yet: {len(opened)}")
    for s in subsystems:
        by_file: Dict[str, List[str]] = {}
        for r in s.routines:
            if r in opened:
                by_file.setdefault(r.file_name, []).append(r.name)
        out += [f"  {s.group_id} {f}: {', '.join(names)}" for f, names in by_file.items()]
    vague = vague_rows(subsystems, replay_plugin)
    out.append(f"\nTicked off by a note shared by {VAGUE_ROWS} or more, and named nowhere: {len(vague)}")
    groups: Dict[Tuple[str, str], List[str]] = {}
    for r in vague:
        groups.setdefault((r.group_id, r.ledger_note), []).append(r.name)
    out += [f"  {g}: {', '.join(names)}\n      \"{note}\"" for (g, note), names in groups.items()]
    plan = replay_plugin / "docs" / "PLAN.md"
    loose = gaps.unplanned(subsystems + (enemies or []), plan.read_text(encoding="utf-8") if plan.is_file() else "")
    out.append(f"\nKnown and not built, with no plan item: {len(loose)}")
    out += [f"  {gaps.key(r)}  {r.ledger_note}" for r in loose]
    named = gaps.named_only(subsystems, CODE_NAMES)
    out.append(f"\nNamed only in a comment of ours, with no row: {len(named)} (named_known.txt: {len(gaps.known(gaps.NAMED_KNOWN))})")
    by_file: Dict[str, List[str]] = {}
    for r in named:
        by_file.setdefault(f"{r.group_id} {r.file_name}", []).append(r.name)
    out += [f"  {f}: {', '.join(names)}" for f, names in by_file.items()]
    pairs = gaps.under_built(subsystems + (enemies or []), gaps.Web(bio2_dir, subsystems + (enemies or []), BODIES))
    out.append(f"\nCalled by a routine we have, with no row of its own (or na not naming it): {len({gaps.key(c) for _, c in pairs})}"
               f" (calls_known.txt: {len(gaps.known(gaps.CALLS_KNOWN))})")
    callers: Dict[str, List[str]] = {}
    for r, c in pairs:
        callers.setdefault(gaps.key(c) + (f" (na: {c.ledger_note})" if c.ledger_status == "na" else ""), []).append(r.name)
    out += [f"  {c}  from {', '.join(sorted(set(rs)))}" for c, rs in sorted(callers.items())]
    return "\n".join(out)


def invented_rows(groups: List[GroupSummary]) -> List[RoutineInfo]:
    return [r for g in groups for r in g.routines if r.ledger_status == "invented"]


def print_next_queue(enemies: List[GroupSummary], subsystems: List[GroupSummary], count: int) -> None:
    items: List[Tuple[int, str, str, str]] = []
    for e in enemies:
        if e.group_id in NPC_IDS:
            continue
        for r in e.routines:
            if r.is_combat_critical and not r.resolved:
                hooks = []
                if r.pl_life_down:
                    hooks.append("Pl_life_down(" + "; ".join(r.pl_life_down) + ")")
                if r.gacha_calls:
                    hooks.append(f"Gacha_ch x{r.gacha_calls}")
                if r.poison_calls:
                    hooks.append("Set_poison(" + "; ".join(r.poison_calls) + ")")
                items.append((r.priority_score, f"{e.group_id}:{r.name}", f"{e.name} ({r.file_name}:{r.line})", ", ".join(hooks)))

    items.sort(key=lambda x: (-x[0], x[1]))
    print(f"=== OPEN COMBAT-CRITICAL ENEMY GAPS ({len(items)}) ===")
    for idx, (score, target, desc, detail) in enumerate(items[:count], 1):
        print(f"{idx}. [{score:>3}] {target:<26} {desc}")
        print(f"      Hooks: {detail}")
        print(f"      Brief: python3 plugin/tools/audit/re_play_bio2_audit.py --bio2 <Bio2/prog> --brief {target}")

    sub_items: List[Tuple[int, str, str, str]] = []
    for s in subsystems:
        for r in s.routines:
            if r.is_open_gameplay:
                tags = ", ".join(r.mechanic_tags) if r.mechanic_tags else r.category
                sub_items.append((r.priority_score, f"{s.group_id}:{r.name}", f"{s.name} ({r.file_name}:{r.line})", tags))
    sub_items.sort(key=lambda x: (-x[0], x[1]))
    made_up = invented_rows(enemies + subsystems)
    print(f"\n=== BUILT ON MADE-UP NUMBERS ({len(made_up)}) ===")
    for r in made_up:
        print(f"  {f'{r.group_id}:{r.name}':<26} {r.file_name}:{r.line}  {r.ledger_note}")
    print(f"\n=== TOP {min(count, len(sub_items))} OPEN SUBSYSTEM GAMEPLAY GAPS (of {len(sub_items)} non-boilerplate) ===")
    for idx, (score, target, desc, detail) in enumerate(sub_items[:count], 1):
        print(f"{idx:>2}. [{score:>3}] {target:<30} {desc} [{detail}]")

    print("\n=== SUBSYSTEM GAMEPLAY PARITY (excluding PSX hardware/UI & bonus-mode) ===")
    print(f"  {'Key':<10} {'Gameplay':>10} {'Parity':>7} {'Open':>5} {'Boil':>5}  {'Raw':>7}  Commands")
    for s in sorted(
        subsystems,
        key=lambda g: (
            sum(1 for r in g.routines if not r.is_boilerplate and r.resolved)
            / max(1, sum(1 for r in g.routines if not r.is_boilerplate))
        ),
    ):
        gp_all = [r for r in s.routines if not r.is_boilerplate]
        gp_done = sum(1 for r in gp_all if r.resolved)
        gp_open = len(gp_all) - gp_done
        boil = sum(1 for r in s.routines if r.is_boilerplate and not r.cited)
        cit = sum(1 for r in s.routines if r.cited)
        pct = 100 if not gp_all else (100 * gp_done) // len(gp_all)
        print(
            f"  {s.group_id:<10} {gp_done:>4}/{len(gp_all):<4} {pct:>5}% {gp_open:>5} {boil:>5}  "
            f"{cit:>3}/{len(s.routines):<3}  --list {s.group_id} | --brief {s.group_id}"
        )


def unmatched(bio2_dir: Path, count: int) -> List[str]:
    """The routines nothing names, sorted (re_play_sort.py), and the first behaviours with a move ours never plays."""
    import re_play_sort as sort     # it reads this module
    found = sort.sort_all(bio2_dir)
    jobs = [j for f in found for j in f.jobs if not j.built and j.unplayed]
    jobs.sort(key=lambda j: (sort.FIGHT.get(j.category, 4), j.group, j.root))
    return sort.headline(found) + [sort.line(j) for j in jobs[:count]] + ["  one of them: plugin/tools/audit/refresh.sh hook <group:routine>"]


def move_table(bio2_dir: Path) -> List[str]:
    import re_play_moves as moves
    import re_play_sort as sort
    out = ["## Animations", "", *sort.headline(sort.sort_all(bio2_dir)), "",
           "| Enemy | RE2 plays, ours never does | Ours plays, RE2's code never does |", "| --- | --- | --- |"]
    for r in moves.reports(bio2_dir):
        if r.missing or r.strange:
            out.append(f"| `{r.group}` | " + (", ".join(f"{b}:{n}" for b, n in r.missing) or "none") + " | "
                       + (", ".join(f"{b}:{n}" for b, n in r.strange) or "none") + " |")
    return out + ["", "Which routines play them: `refresh.sh moves EM10`. All it takes to hook one up: `refresh.sh hook <group:routine>`.", ""]


def write_csv(groups: List[GroupSummary], out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    with out_path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow([
            "kind", "group_id", "group_name", "bio2_file", "line", "end_line", "routine",
            "category", "combat_critical", "cited_in_replay", "ledger_status", "resolved",
            "priority_score", "mechanics", "pl_life_down", "gacha_calls", "set_poison",
            "sound_ids", "esp_calls", "blood_calls", "sets_player_routine", "replay_files",
        ])
        for g in groups:
            for r in g.routines:
                w.writerow([
                    g.kind, g.group_id, g.name, r.file_name, r.line, r.end_line, r.name,
                    r.category, "yes" if r.is_combat_critical else "no",
                    "yes" if r.cited else "no", r.ledger_status, "yes" if r.resolved else "no",
                    r.priority_score, " ".join(r.mechanic_tags), " | ".join(r.pl_life_down),
                    r.gacha_calls, " | ".join(r.poison_calls), " ".join(r.sound_ids),
                    r.esp_calls, r.blood_calls, "yes" if r.sets_player_routine else "no",
                    " ".join(r.cited_in),
                ])


def write_json(groups: List[GroupSummary], out_path: Path) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    payload = []
    for g in groups:
        payload.append({
            "kind": g.kind,
            "group_id": g.group_id,
            "name": g.name,
            "files": g.files,
            "replay_files": sorted(g.replay_files),
            "ctest_hints": CTEST_HINTS.get(g.group_id, []),
            "sound_ids": sorted(g.sound_ids),
            "esp_total": g.esp_total,
            "blood_total": g.blood_total,
            "routines": [
                {
                    **asdict(r),
                    "combat_critical": r.is_combat_critical,
                    "cited": r.cited,
                    "resolved": r.resolved,
                    "priority_score": r.priority_score,
                    "mechanics": r.mechanic_tags,
                }
                for r in g.routines
            ],
        })
    out_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")


def format_markdown(enemies: List[GroupSummary], subsystems: List[GroupSummary], bio2_dir: Path) -> str:
    lines: List[str] = []
    lines.append("# Bio2-DS Systemic Gameplay & Enemy Audit")
    lines.append("")
    lines.append(
        "Auto-generated by `plugin/tools/audit/re_play_bio2_audit.py` against "
        f"`{bio2_dir.name}` and RE-Play's production C/H sources. "
        "To generate a compact AI task packet for any item below, run `--brief <ID>` or `--brief <ID>:<Routine>`."
    )
    lines.append("")

    made_up = invented_rows(enemies + subsystems)
    if made_up:
        lines += ["## Built on made-up numbers", "", "These work in the game, but not by RE2's rules.", "",
                  "| Routine | File:Line | What is made up |", "| --- | --- | --- |"]
        lines += [f"| `{r.group_id}:{r.name}` | `{r.file_name}:{r.line}` | {r.ledger_note} |" for r in made_up]
        lines.append("")

    if enemies:
        lines += move_table(bio2_dir)
        combat = [e for e in enemies if e.group_id not in NPC_IDS]
        total_funcs = sum(len(e.routines) for e in combat)
        total_crit = sum(sum(1 for r in e.routines if r.is_combat_critical) for e in combat)
        resolved_crit = sum(sum(1 for r in e.routines if r.is_combat_critical and r.resolved) for e in combat)
        limb_e = [e.group_id for e in combat if any(r.has_limb_loss for r in e.routines)]
        fire_e = [e.group_id for e in combat if any(r.has_fire_acid for r in e.routines)]
        spawn_e = [e.group_id for e in combat if any(r.has_spawn for r in e.routines)]
        wall_e = [e.group_id for e in combat if any(r.has_wall_ceil for r in e.routines)]
        vib_e = [e.group_id for e in combat if any(r.has_pad_vib for r in e.routines)]

        lines.append("## 1. Enemy Coverage Overview (24 Combat Enemies, excluding NPCs)")
        lines.append("")
        lines.append(f"- **Enemy routines scanned**: {total_funcs} across {sum(len(e.files) for e in combat)} `EM*.C` files")
        lines.append(f"- **Combat-critical routines** (`Pl_life_down`, `Gacha_ch`, `Set_poison`): **{resolved_crit}/{total_crit}** cited or triaged")
        lines.append(f"- **Enemies with limb/parts detachment**: {len(limb_e)} ({', '.join(f'`{x}`' for x in limb_e)})")
        lines.append(f"- **Enemies with fire/burn/acid reactions**: {len(fire_e)} ({', '.join(f'`{x}`' for x in fire_e)})")
        lines.append(f"- **Enemies with child spawns/births**: {len(spawn_e)} ({', '.join(f'`{x}`' for x in spawn_e)})")
        lines.append(f"- **Enemies with wall/ceiling/ledge logic**: {len(wall_e)} ({', '.join(f'`{x}`' for x in wall_e)})")
        lines.append(f"- **Enemies with pad-vibration/impact hooks**: {len(vib_e)} ({', '.join(f'`{x}`' for x in vib_e)})")
        lines.append("")

        lines.append("### Per-Enemy Mechanic Matrix")
        lines.append("")
        lines.append("| ID | Enemy | Rtn | Cited | Crit | Open | Limb | Fire | Wep | Spawn | Wall | Vib | SE | ESP |")
        lines.append("| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |")
        for e in enemies:
            crit = [r for r in e.routines if r.is_combat_critical]
            open_c = [r for r in crit if not r.resolved]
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
                f"{len(crit)-len(open_c)}/{len(crit)} | **{len(open_c)}** | "
                f"{c_limb or '—'} | {c_fire or '—'} | {c_wep or '—'} | {c_spn or '—'} | "
                f"{c_wall or '—'} | {c_vib or '—'} | {len(e.sound_ids)} | {e.esp_total} |"
            )

        lines.append("")
        lines.append("### Open Combat-Critical Enemy Routines (`Pl_life_down` / `Gacha_ch` / `Set_poison`)")
        lines.append("")
        lines.append("| Enemy | File:Line | Routine | Mechanics | `Pl_life_down` | `Gacha_ch` | `Set_poison` |")
        lines.append("| --- | --- | --- | --- | --- | ---: | --- |")
        open_rows = 0
        for e in combat:
            for r in e.routines:
                if r.is_combat_critical and not r.resolved:
                    open_rows += 1
                    dmg = "; ".join(f"`{x}`" for x in r.pl_life_down) if r.pl_life_down else "—"
                    poi = "; ".join(f"`{x}`" for x in r.poison_calls) if r.poison_calls else "—"
                    tags = ", ".join(r.mechanic_tags)
                    lines.append(
                        f"| `{e.group_id}` {e.name} | `{r.file_name}:{r.line}` | `{r.name}` | {tags} | {dmg} | {r.gacha_calls} | {poi} |"
                    )
        if open_rows == 0:
            lines.append("| — | — | All combat-critical routines are cited or triaged! | — | — | 0 | — |")

        lines.append("")
        lines.append("### Uncited Deep-Mechanic Enemy Routines (Limb / Fire / Spawn / Wall / Pad-Vib)")
        lines.append("")
        lines.append("| Enemy | File:Line | Routine | Mechanics |")
        lines.append("| --- | --- | --- | --- |")
        deep_count = 0
        for e in combat:
            for r in e.routines:
                if not r.resolved and not r.is_combat_critical and (
                    r.has_limb_loss or r.has_fire_acid or r.has_spawn or r.has_wall_ceil or r.has_pad_vib
                ):
                    deep_count += 1
                    tags = ", ".join(t for t in r.mechanic_tags if t != "wep-react")
                    lines.append(f"| `{e.group_id}` {e.name} | `{r.file_name}:{r.line}` | `{r.name}` | {tags} |")
        if deep_count == 0:
            lines.append("| — | — | None | — |")

    if subsystems:
        lines.append("")
        lines.append("## 2. Everything Outside the Enemies' Own Files")
        lines.append("")
        lines.append("| Subsystem | Files | Gameplay Parity | Open Gameplay | Boilerplate | Raw Cited | Sample RE-Play Files |")
        lines.append("| --- | ---: | ---: | ---: | ---: | ---: | --- |")
        for s in subsystems:
            cited_r = sum(1 for r in s.routines if r.cited)
            gp_all = [r for r in s.routines if not r.is_boilerplate]
            gp_done = sum(1 for r in gp_all if r.resolved)
            gp_open = len(gp_all) - gp_done
            boil = sum(1 for r in s.routines if r.is_boilerplate and not r.cited)
            pct = 100 if not gp_all else (100 * gp_done) // len(gp_all)
            sample_rf = ", ".join(f"`{os.path.basename(f)}`" for f in sorted(s.replay_files)[:4]) or "—"
            lines.append(
                f"| **{s.name}** (`{s.group_id}`) | {len(s.files)} | {gp_done}/{len(gp_all)} ({pct}%) | "
                f"**{gp_open}** | {boil} | {cited_r}/{len(s.routines)} | {sample_rf} |"
            )

        lines += ["", "Files skipped whole, and why:", ""]
        lines += [f"- `{f}`: {why}" for f, (_, why) in sorted(SKIPPED_FILES.items())]
        todo = [r for s in subsystems for r in s.routines if r.ledger_status == "todo"]
        lines += ["", f"### Known and Not Built ({len(todo)})", "", "| Routine | File:Line | What it does |", "| --- | --- | --- |"]
        lines += [f"| `{r.group_id}:{r.name}` | `{r.file_name}:{r.line}` | {r.ledger_note} |" for r in todo]
        for s in subsystems:
            lines.append("")
            lines.append(f"### Subsystem: {s.name} (`{s.group_id}`)")
            lines.append("")
            lines.append("| File | Routines | Cited | Open Gameplay Routines (first 15) |")
            lines.append("| --- | ---: | ---: | --- |")
            by_file: Dict[str, List[RoutineInfo]] = {}
            for r in s.routines:
                by_file.setdefault(r.file_name, []).append(r)
            for fname in s.files:
                rlist = by_file.get(fname, [])
                cited_n = sum(1 for r in rlist if r.cited)
                open_gp = [r.name for r in rlist if r.is_open_gameplay]
                boil_n = sum(1 for r in rlist if r.is_boilerplate and not r.cited)
                preview = ", ".join(f"`{x}`" for x in open_gp[:15])
                if len(open_gp) > 15:
                    preview += f" *(+{len(open_gp) - 15} more)*"
                if not preview:
                    preview = f"*(0 open gameplay; {boil_n} PSX/bonus skipped)*" if boil_n else "*(all resolved)*"
                lines.append(f"| `{fname}` | {len(rlist)} | {cited_n} | {preview} |")

    lines.append("")
    return "\n".join(lines)


def print_summary(enemies: List[GroupSummary], subsystems: List[GroupSummary]) -> None:
    if enemies:
        print("=== ENEMIES (EM10-EM3F) ===")
        print(f"{'ID':<5} {'Enemy':<26} {'Rtn':>4} {'Cit':>4} {'Crit':>7} {'Opn':>3} {'Lmb':>3} {'Fir':>3} {'Wep':>3} {'Spn':>3} {'Wal':>3} {'Vib':>3} {'SE':>3}")
        print("-" * 82)
        for e in enemies:
            crit = [r for r in e.routines if r.is_combat_critical]
            opn = [r for r in crit if not r.resolved]
            cit = sum(1 for r in e.routines if r.cited)
            lmb = sum(1 for r in e.routines if r.has_limb_loss)
            fir = sum(1 for r in e.routines if r.has_fire_acid)
            wep = sum(1 for r in e.routines if r.has_weapon_react)
            spn = sum(1 for r in e.routines if r.has_spawn)
            wal = sum(1 for r in e.routines if r.has_wall_ceil)
            vib = sum(1 for r in e.routines if r.has_pad_vib)
            print(
                f"{e.group_id:<5} {e.name[:26]:<26} {len(e.routines):>4} {cit:>4} "
                f"{len(crit)-len(opn):>3}/{len(crit):<3} {len(opn):>3} "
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
    default_ledger = Path(__file__).resolve().parent / "re2_audit_status.tsv"
    ap = argparse.ArgumentParser(description="Systemic RE-Play vs Bio2-DS audit & AI task-packet generator")
    ap.add_argument("--bio2", required=True, type=Path, help="Path to Bio2/prog directory")
    ap.add_argument("--decomp", default=None, type=Path, help="Optional path to nikitaluger/resident-evil-2-dualshock-decomp")
    ap.add_argument("--replay", default=default_replay, type=Path, help="Path to re-play repo root")
    ap.add_argument("--ledger", default=default_ledger, type=Path, help="Status ledger TSV path")
    ap.add_argument("--init-ledger", action="store_true", help="Create/sync status ledger with open combat-critical gaps")
    ap.add_argument("--scope", choices=["all", "enemies", "subsystems"], default="all")
    ap.add_argument("--enemy", default=None, help="Filter to one enemy (e.g. EM28 or 0x28)")
    ap.add_argument("--subsystem", default=None, choices=sorted(SUBSYSTEM_SPECS.keys()), help="Filter to one subsystem")
    ap.add_argument("--brief", default=None, help="Output compact AI task packet (e.g. EM24, EM24:Em24_mv0a, objects)")
    ap.add_argument("--outside", action="store_true", help="Everything outside the fights that isn't shown to be built")
    ap.add_argument("--compare", default=None, metavar="GROUP:ROUTINE", help="One RE2 routine beside our code that names it")
    ap.add_argument("--audit-numbers", default=None, metavar="TARGET", help="Batch-scan cited routines in one enemy/subsystem for constants not in RE2")
    ap.add_argument("--check", action="store_true", help="Verify ledger entries, 0 open combat-critical gaps, and 0 invented rows (exit non-zero on failure)")
    ap.add_argument("--list", default=None, metavar="TARGET", help="List all open gameplay routines in one enemy or subsystem")
    ap.add_argument("--triage", nargs="+", metavar=("GROUP:ROUTINE", "STATUS"), help="Record triage in ledger (supports globs like weapons:pl_w*_t2_move): --triage group:pattern status [note...]")
    ap.add_argument("--ctest-hints", default=None, metavar="TARGET", help="Print space-separated CTest names for a target (used by verify.sh)")
    ap.add_argument("--include-boilerplate", action="store_true", help="Include PSX hardware/UI and bonus-mode routines in --list / --brief")
    ap.add_argument("--brief-out", type=Path, default=None, help="Write --brief output to a file instead of stdout")
    ap.add_argument("--max-funcs", type=int, default=5, help="Max routines extracted by --brief (default 5)")
    ap.add_argument("--max-lines", type=int, default=100, help="Max lines per extracted routine in --brief (default 100)")
    ap.add_argument("--next", type=int, default=0, metavar="N", help="Print top N priority AI tasks with --brief commands")
    ap.add_argument("--csv", type=Path, default=None, help="Write full per-routine CSV")
    ap.add_argument("--json", type=Path, default=None, help="Write machine-readable JSON")
    ap.add_argument("--md", type=Path, default=None, help="Write Markdown audit report")
    args = ap.parse_args(argv)

    fn_citations, file_citations = scan_replay_citations(args.replay)
    ledger = load_ledger(args.ledger)

    if args.ctest_hints:
        key = args.ctest_hints.split(":", 1)[0]
        norm = key.upper().replace("0X", "EM")
        if re.fullmatch(r"[0-9A-F]{2}", norm):
            norm = "EM" + norm
        hints = CTEST_HINTS.get(norm) or CTEST_HINTS.get(key.lower()) or ["re-battle"]
        print(" ".join(hints + ["re-game-names"]))
        return 0

    if args.triage:
        if len(args.triage) < 2:
            ap.error("--triage requires at least <group>:<routine> <status>")
        t_target, t_status = args.triage[0], args.triage[1]
        t_note = " ".join(args.triage[2:]) if len(args.triage) > 2 else ""
        t_group, sep, t_routine = t_target.partition(":")
        if not sep or not t_routine:
            ap.error("--triage target must be <group>:<routine-or-glob> (e.g. weapons:pl_w*_t2_move)")
        every = run_enemy_audit(args.bio2, {}, {}) + run_subsystem_audit(args.bio2, {}, {})
        grp = find_group(t_group, every, every)
        if any(ch in t_routine for ch in "*?["):
            matched = [r.name for r in grp.routines if fnmatch.fnmatchcase(r.name.lower(), t_routine.lower())]
            if not matched:
                sys.exit(f"{grp.group_id} has no routines matching '{t_routine}'")
            refuse_unproven(grp.group_id, matched, t_status, t_note, args.replay / "plugin")
            triage_ledger_many(args.ledger, ledger, grp.group_id, matched, t_status, t_note)
            preview = ", ".join(matched[:6]) + (f" (+{len(matched) - 6} more)" if len(matched) > 6 else "")
            print(f"Triaged {len(matched)} routines in {grp.group_id} -> {t_status}: {preview}")
        else:
            exact = next((r.name for r in grp.routines if r.name.lower() == t_routine.lower()), None)
            if not exact:
                sys.exit(f"{grp.group_id} has no routine {t_routine}")
            refuse_unproven(grp.group_id, [exact], t_status, t_note, args.replay / "plugin")
            triage_ledger_many(args.ledger, ledger, grp.group_id, [exact], t_status, t_note)
            print(f"Triaged {grp.group_id}:{exact} -> {t_status}" + (f" ({t_note})" if t_note else ""))
        return 0

    need_all = bool(args.outside or args.brief or args.compare or args.audit_numbers or args.check or args.list or args.next or args.init_ledger)
    enemies: List[GroupSummary] = []
    subsystems: List[GroupSummary] = []

    if need_all or (args.scope in ("all", "enemies") and not args.subsystem):
        enemies = run_enemy_audit(args.bio2, fn_citations, file_citations, None if need_all else args.enemy)
    if need_all or (args.scope in ("all", "subsystems") and not args.enemy):
        subsystems = run_subsystem_audit(args.bio2, fn_citations, file_citations, None if need_all else args.subsystem)

    apply_ledger(enemies + subsystems, ledger)

    if args.init_ledger:
        added = save_ledger(args.ledger, ledger, enemies)
        print(f"Synced ledger {args.ledger} (+{added} new rows, {len(ledger) + added} total)")
        ledger = load_ledger(args.ledger)
        apply_ledger(enemies + subsystems, ledger)

    if args.check:
        issues: List[str] = []
        by_group = {g.group_id.upper(): {r.name.lower() for r in g.routines} for g in enemies + subsystems}
        for (gid_u, rtn_l), ent in sorted(ledger.items()):
            if gid_u not in by_group:
                issues.append(f"ledger: unknown group '{ent.group_id}' for routine '{ent.routine}'")
            elif rtn_l not in by_group[gid_u]:
                issues.append(f"ledger: '{ent.group_id}' has no Bio2 routine '{ent.routine}'")
        ours = {p.name for p in args.replay.rglob("*.[ch]") if "build" not in p.relative_to(args.replay).parts}
        for ent in ledger.values():
            for named in re.findall(r"\bpe_\w+\.[ch]\b", ent.note):
                if named not in ours:
                    issues.append(f"ledger: '{ent.group_id}:{ent.routine}' names {named}, which doesn't exist")
        listed = proof.known()
        for row in proof.unproven(proof.rows(args.ledger), args.replay / "plugin"):
            if row not in listed:
                issues.append(f"ledger: '{row}' is marked as built and nothing shows it (re_play_proof.py)")
        open_crit = [
            f"{e.group_id}:{r.name}"
            for e in enemies
            if e.group_id not in NPC_IDS
            for r in e.routines
            if r.is_combat_critical and not r.resolved
        ]
        for missed in unscanned_files(args.bio2):
            issues.append(f"{missed} is in no enemy and no subsystem: put it in SUBSYSTEM_SPECS")
        vague, old = {f"{r.group_id}:{r.name}" for r in vague_rows(subsystems, args.replay / "plugin")}, proof.known(VAGUE_KNOWN)
        issues += [f"ledger: '{r}' is ticked off by a note many share: say what of ours does it" for r in sorted(vague - old)]
        issues += [f"{r} is in vague_known.txt and has a note of its own now: take it out" for r in sorted(old - vague)]
        plan_md = args.replay / "plugin" / "docs" / "PLAN.md"
        issues += [f"ledger: '{gaps.key(r)}' is todo with no plan item: add one to PLAN.md and say 'PLAN <n>' in its note"
                   for r in gaps.unplanned(enemies + subsystems, plan_md.read_text(encoding="utf-8") if plan_md.is_file() else "")]
        named, old = {gaps.key(r) for r in gaps.named_only(subsystems, CODE_NAMES)}, gaps.known(gaps.NAMED_KNOWN)
        issues += [f"ledger: '{r}' is named only in a comment of ours: read it against ours and give it a row" for r in sorted(named - old)]
        issues += [f"{r} is in named_known.txt and has a row or code now: take it out" for r in sorted(old - named)]
        called = {gaps.key(c) for _, c in gaps.under_built(enemies + subsystems, gaps.Web(args.bio2, enemies + subsystems, BODIES))}
        old = gaps.known(gaps.CALLS_KNOWN)
        issues += [f"ledger: '{r}' is called by a routine we have and has no row of its own (or its na doesn't name that "
                   "caller): read it beside the caller and give it one" for r in sorted(called - old)]
        issues += [f"{r} is in calls_known.txt and is answered now: take it out" for r in sorted(old - called)]
        unread_set, old = set(settings.unread(our_sources(args.replay / "plugin"))), settings.known()
        issues += [f"setting '{s}' is chosen by the player and nothing reads it: make it do what it says, or say why "
                   "in settings_known.txt" for s in sorted(unread_set - old)]
        issues += [f"{s} is in settings_known.txt and is read now: take it out" for s in sorted(old - unread_set)]
        inv = [f"{r.group_id}:{r.name}" for r in invented_rows(enemies + subsystems)]
        if open_crit:
            issues.append(f"open combat-critical enemy gaps ({len(open_crit)}): {', '.join(open_crit[:8])}")
        if inv:
            issues.append(f"invented-number rows ({len(inv)}): {', '.join(inv[:8])}")
        if issues:
            for msg in issues:
                print(f"FAIL: {msg}", file=sys.stderr)
            return 1
        unseen = sum(1 for s in subsystems for r in s.routines if r.is_open_gameplay and r.ledger_status != "todo")
        todo = sum(1 for s in subsystems for r in s.routines if r.ledger_status == "todo")
        fight_todo = sum(1 for e in enemies for r in e.routines if r.ledger_status == "todo")   # gaps that deal no damage
        print(f"audit check ok ({len(ledger)} ledger rows valid, 0 open combat-critical, {fight_todo} other fight gaps "
              f"planned, 0 invented; outside the fights "
              f"{todo} known and not built, {unseen} not looked at, {len(vague)} ticked off by a shared note, "
              f"{len(named)} named only in a comment; {len(called)} called by ours with no row; {len(unread_set)} setting nothing "
              f"reads)")
        return 0

    if args.audit_numbers:
        group = find_group(args.audit_numbers, enemies, subsystems)
        cited_names = [r.name for r in group.routines if r.cited]
        print(audit_numbers(group.group_id, group.files, cited_names, args.bio2, args.replay / "plugin"))
        return 0

    if args.outside:
        print(outside_report(subsystems, args.bio2, args.replay / "plugin", enemies))
        return 0

    if args.list:
        print_list_group(args.list, enemies, subsystems, args.include_boilerplate)
        return 0

    if args.compare:
        group = find_group(args.compare.split(":", 1)[0], enemies, subsystems)
        if ":" not in args.compare:
            ap.error("--compare needs <group>:<routine> (e.g. EM10:Em10_Damage)")
        want = args.compare.split(":", 1)[1].lower()
        row = next((r for r in group.routines if r.name.lower() == want), None)
        try:
            print(compare(args.compare, args.bio2, group.files, row.ledger_status if row else "",
                          row.ledger_note if row else "", args.replay / "plugin"))
        except ValueError as e:
            sys.exit(str(e))
        return 0

    if args.brief:
        packet = generate_brief(
            args.brief, args.bio2, enemies, subsystems, args.max_funcs, args.max_lines, args.include_boilerplate,
            replay_root=args.replay, decomp_root=args.decomp,
        )
        if args.brief_out:
            args.brief_out.parent.mkdir(parents=True, exist_ok=True)
            args.brief_out.write_text(packet, encoding="utf-8")
            print(f"Wrote AI brief: {args.brief_out}")
        else:
            print(packet)
        return 0

    if args.next > 0:
        print_next_queue(enemies, subsystems, args.next)
        print("\n=== ENEMY BEHAVIOURS NOTHING OF OURS NAMES ===")
        print("\n".join(unmatched(args.bio2, args.next)))
        return 0

    print_summary(enemies, subsystems)

    if args.csv:
        write_csv(enemies + subsystems, args.csv)
        print(f"\nWrote CSV: {args.csv}")
    if args.json:
        write_json(enemies + subsystems, args.json)
        print(f"Wrote JSON: {args.json}")
    if args.md:
        args.md.parent.mkdir(parents=True, exist_ok=True)
        args.md.write_text(format_markdown(enemies, subsystems, args.bio2), encoding="utf-8")
        print(f"Wrote Markdown: {args.md}")

    return 0


if __name__ == "__main__":
    sys.exit(main())
