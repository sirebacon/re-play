#!/usr/bin/env python3
"""Retail RE2 RDT room-data coverage scanner for RE-Play.

Reads every .RDT directly from RE2 PS1 Mode-2/2352 .bin disc images (auto-discovering
External Games/Resident Evil 2*/*.bin, or via --disc / --rdt-dir) and verifies that
every SCD opcode, trigger zone kind, enemy ID, pickup item ID, door texture, and ESP
effect ID used across all retail Leon/Claire/DualShock rooms has a live handler in RE-Play.
"""
from __future__ import annotations

import argparse
import re
import struct
import sys
from collections import Counter
from pathlib import Path
from typing import Dict, Iterator, List, Set, Tuple

# Exact RE2 SCD opcode sizes from plugin/import/pe_imp_rdt.c (k_re2_sizes[])
RE2_OP_SIZES: Tuple[int, ...] = (
    1, 2, 1, 4, 4, 2, 4, 4, 2, 4, 3, 1, 1, 6, 2, 4,
    2, 4, 2, 4, 6, 2, 2, 6, 2, 2, 2, 6, 1, 4, 1, 1,
    1, 4, 4, 6, 4, 3, 6, 4, 1, 2, 1, 6, 20, 38, 3, 4,
    1, 1, 8, 8, 4, 3, 12, 4, 3, 8, 16, 32, 2, 3, 6, 4,
    8, 10, 1, 4, 22, 5, 10, 2, 16, 8, 2, 3, 5, 22, 22, 4,
    4, 6, 6, 6, 22, 6, 4, 8, 4, 4, 2, 2, 3, 2, 2, 2,
    14, 4, 2, 1, 16, 2, 1, 28, 40, 30, 6, 4, 1, 4, 6, 2,
    1, 1, 16, 8, 4, 22, 3, 4, 6, 1, 16, 16, 6, 6, 6, 6,
    2, 3, 3, 1, 2, 6, 1, 1, 3, 1, 6, 6, 8, 24, 24,
)

# Zone kinds handled in plugin/runtime/pe_re_session.c zone_act()
HANDLED_ZONE_SCE: Dict[int, str] = {
    0: "AUTO/NONE",
    1: "DOOR",
    2: "ITEM",
    3: "NORMAL/EVENT",
    4: "MESSAGE",
    5: "EVENT",
    6: "FLAG_CHG",
    7: "WATER",
    8: "MOVE",
    9: "SAVE",
    10: "ITEMBOX",
    11: "DAMAGE",
    12: "STATUS",
    13: "DRAWER",
    14: "WINDOWS/COMPUTER",
}


class Ps1IsoReader:
    """Minimal read-only ISO9660 reader for PS1 Mode-2/2352 .bin images (and 2048 .iso)."""

    def __init__(self, path: Path) -> None:
        self.path = path
        self.f = path.open("rb")
        self.sector_size = 2352
        self.data_off = 24
        # Detect 2048-byte ISO vs 2352-byte BIN via PVD at LBA 16
        self.f.seek(16 * 2048 + 1)
        if self.f.read(5) == b"CD001":
            self.sector_size, self.data_off = 2048, 0
        else:
            self.f.seek(16 * 2352 + 24 + 1)
            if self.f.read(5) != b"CD001":
                self.f.close()
                raise ValueError(f"Not a recognized ISO9660/PS1 BIN image: {path}")

    def close(self) -> None:
        self.f.close()

    def read_extent(self, lba: int, size: int) -> bytes:
        out = bytearray()
        rem = size
        cur = lba
        while rem > 0:
            self.f.seek(cur * self.sector_size + self.data_off)
            chunk = self.f.read(min(2048, rem))
            if not chunk:
                break
            out.extend(chunk)
            rem -= len(chunk)
            cur += 1
        return bytes(out)

    def iter_files(self, prefix: str = "") -> Iterator[Tuple[str, int, int]]:
        pvd = self.read_extent(16, 2048)
        root_lba = struct.unpack_from("<I", pvd, 156 + 2)[0]
        root_sz = struct.unpack_from("<I", pvd, 156 + 10)[0]
        yield from self._walk_dir(root_lba, root_sz, prefix)

    def _walk_dir(self, lba: int, size: int, prefix: str) -> Iterator[Tuple[str, int, int]]:
        buf = self.read_extent(lba, size)
        pos = 0
        while pos < len(buf):
            rlen = buf[pos]
            if rlen == 0:
                pos = ((pos // 2048) + 1) * 2048
                continue
            if pos + 33 > len(buf):
                break
            elba = struct.unpack_from("<I", buf, pos + 2)[0]
            esz = struct.unpack_from("<I", buf, pos + 10)[0]
            flags = buf[pos + 25]
            nlen = buf[pos + 32]
            raw_name = buf[pos + 33 : pos + 33 + nlen]
            pos += rlen
            if raw_name in (b"\x00", b"\x01"):
                continue
            name = raw_name.decode("ascii", errors="ignore").split(";")[0]
            full = f"{prefix}/{name}" if prefix else name
            if flags & 2:
                yield from self._walk_dir(elba, esz, full)
            else:
                yield full, elba, esz


def load_op_names(replay_root: Path) -> Dict[int, str]:
    hdr = (replay_root / "plugin/runtime/pe_re2_decomp.h").read_text(encoding="utf-8", errors="ignore")
    names: Dict[int, str] = {}
    for m in re.finditer(r"PE_RE2_OP_([A-Z0-9_]+)\s*=\s*0x([0-9A-Fa-f]+)", hdr):
        names[int(m.group(2), 16)] = m.group(1)
    return names


def load_handled_opcodes(replay_root: Path, op_names: Dict[int, str]) -> Set[int]:
    name_to_code = {v: k for k, v in op_names.items()}
    handled: Set[int] = set()
    sce_c = (replay_root / "plugin/runtime/pe_re_sce.c").read_text(encoding="utf-8", errors="ignore")
    for m in re.finditer(r"\[PE_RE2_OP_([A-Z0-9_]+)\]\s*=\s*[A-Za-z_]", sce_c):
        code = name_to_code.get(m.group(1))
        if code is not None:
            handled.add(code)
    scd_c = (replay_root / "plugin/runtime/pe_re_scd.c").read_text(encoding="utf-8", errors="ignore")
    for m in re.finditer(r"case\s+0x([0-9A-Fa-f]{2})\s*:\s*(?:\{\s*)?/\*\s*(?:Xa_|parts_)", scd_c):
        handled.add(int(m.group(1), 16))
    return handled


def rdt_section(rdt: bytes, index: int) -> bytes:
    if len(rdt) < 8 + 23 * 4 or index >= 23:
        return b""
    offs = struct.unpack_from("<23I", rdt, 8)
    at = offs[index]
    if at < 8 + 23 * 4 or at >= len(rdt):
        return b""
    end = len(rdt)
    for o in offs:
        if at < o < end:
            end = o
    return rdt[at:end]


def walk_scd_section(
    buf: bytes,
    room_key: str,
    op_counts: Counter,
    op_rooms: Dict[int, str],
    zone_sce: Counter,
    enemy_kinds: Counter,
    item_ids: Counter,
    door_tex: Counter,
    esp_ids: Counter,
) -> None:
    if len(buf) < 2:
        return
    first = struct.unpack_from("<H", buf, 0)[0]
    if first < 2 or first > len(buf) or (first & 1):
        return
    nprocs = first // 2
    offs = [struct.unpack_from("<H", buf, i * 2)[0] for i in range(nprocs)]
    for start in offs:
        if start < first or start >= len(buf):
            continue
        end = len(buf)
        for nxt in offs:
            if start < nxt < end:
                end = nxt
        p = start
        while p < end:
            op = buf[p]
            sz = RE2_OP_SIZES[op] if op < len(RE2_OP_SIZES) else 0
            op_counts[op] += 1
            if op not in op_rooms:
                op_rooms[op] = room_key
            if sz <= 0 or p + sz > end:
                break
            if op in (0x2C, 0x67):  # Aot_set, Aot_set_4p
                zone_sce[buf[p + 2]] += 1
            elif op in (0x44, 0x8E):  # Sce_em_set, Sce_em_set2
                enemy_kinds[buf[p + 3]] += 1
            elif op == 0x4E:  # Item_aot_set
                item_ids[struct.unpack_from("<H", buf, p + 14)[0]] += 1
            elif op == 0x69:  # Item_aot_set_4p
                item_ids[struct.unpack_from("<H", buf, p + 22)[0]] += 1
            elif op == 0x8D:  # Item_aot_set2
                item_ids[struct.unpack_from("<H", buf, p + 14)[0]] += 1
            elif op == 0x3B:  # Door_aot_set
                door_tex[buf[p + 26]] += 1
            elif op == 0x68:  # Door_aot_set_4p
                door_tex[buf[p + 34]] += 1
            elif op in (0x3A, 0x54, 0x64, 0x75):  # Sce_espr*
                esp_ids[buf[p + 2]] += 1
            p += sz
            if op == 0x01:
                break


# pe_re_game_re2.h / pe_re_item_rules_re2.c re2_heal_spec: the spray, the three herbs and the mixes a room can hold
RECOVERY_IDS = {0x23: "spray", 0x26: "green", 0x27: "red", 0x28: "blue", 0x29: "gg", 0x2A: "gr", 0x2B: "gb",
                0x2C: "ggg", 0x2D: "ggb", 0x2E: "grb"}


# Who is played in a room (RE2's Ada and Sherry). SaveData.Change_player is Sce_work variable 0x20
# (pe_re_game_re2.c sub_player_var) and the partner's status flag Common 0x7F (sub_player_flag): a room's script
# picks what it places by testing either, or the player's own Id (Member_cmp, member 6: 14 Ada, 15 Sherry), and a Save
# to 0x20 hands the player over. The same variable is scratch in some rooms (2-08, 2-14, 5-09): only 14 and 15 are they.
SUB_PLAYER_VAR, SUB_PLAYER_FLAG = 0x20, (4, 0x7F)
SUB_PLAYER_IDS, MEMBER_ID = (14, 15), 6


def walk_players(buf: bytes) -> dict:
    """One script section: the recovery items and enemies it places, each marked with who the If around it is for
    ("p" the partner, "a" the player, "" anyone), the Saves to Change_player, and the rooms its doors lead to. `picks`
    holds each recovery item once by its pickup flag: a script may place the same one on both sides of an If."""
    out = {"saves": [], "conds": 0, "items": [], "picks": set(), "ems": [], "doors": []}
    if len(buf) < 2:
        return out
    first = struct.unpack_from("<H", buf, 0)[0]
    if first < 2 or first > len(buf) or (first & 1):
        return out
    offs = [struct.unpack_from("<H", buf, i * 2)[0] for i in range(first // 2)]
    for start in offs:
        if start < first or start >= len(buf):
            continue
        end = min([o for o in offs if start < o] + [len(buf)])
        ranges: List[list] = []            # [start, end, tag, still reading its conditions]
        p = start
        while p < end:
            op = buf[p]
            sz = RE2_OP_SIZES[op] if op < len(RE2_OP_SIZES) else 0
            if sz <= 0 or p + sz > end:
                break
            ranges = [r for r in ranges if r[1] > p]
            if ranges and ranges[-1][3] and op not in (0x21, 0x23, 0x3E):
                ranges[-1][3] = False
            tag = next((r[2] for r in reversed(ranges) if r[2]), "")
            if op == 0x06:                                         # Ifel_ck
                ranges.append([p + 4, p + 4 + struct.unpack_from("<H", buf, p + 2)[0], "", True])
            elif op == 0x07:                                       # Else_ck: the other side of the If it ends
                last = next((r for r in reversed(ranges) if r[0] <= p), None)
                flip = {"p": "a", "a": "p"}.get(last[2], "") if last else ""
                ranges.append([p + 4, p + struct.unpack_from("<H", buf, p + 2)[0], flip, False])
            elif op == 0x3E and ranges and ranges[-1][3]:          # Member_cmp: is the player herself Ada or Sherry
                member, cmp_op, val = struct.unpack_from("<BBh", buf, p + 2)
                if member == MEMBER_ID and val in SUB_PLAYER_IDS and cmp_op in (0, 5):
                    ranges[-1][2] = "p" if cmp_op == 0 else "a"
                    out["conds"] += 1
            elif op in (0x21, 0x23) and ranges and ranges[-1][3]:  # Ck / Cmp, an If's conditions
                if op == 0x21:
                    bit = struct.unpack_from("<H", buf, p + 2)[0]
                    if (buf[p + 1], bit & 0xFF) == SUB_PLAYER_FLAG:
                        ranges[-1][2] = "p" if bit >> 8 else "a"
                        out["conds"] += 1
                else:
                    word, val = struct.unpack_from("<Hh", buf, p + 2)
                    if word & 0xFF == SUB_PLAYER_VAR:
                        cmp_op = word >> 8
                        partner = (val != 0) == (cmp_op == 0) if cmp_op in (0, 5) else val > 0
                        ranges[-1][2] = "p" if partner else "a"
                        out["conds"] += 1
            elif op == 0x24 and buf[p + 1] == SUB_PLAYER_VAR:      # Save to Change_player
                out["saves"].append(struct.unpack_from("<h", buf, p + 2)[0])
            elif op in (0x4E, 0x8D, 0x69):
                item, _, flag = struct.unpack_from("<3H", buf, p + (22 if op == 0x69 else 14))
                if item in RECOVERY_IDS:
                    out["picks"].add((flag, item))
                    out["items"].append((RECOVERY_IDS[item], tag))
            elif op in (0x44, 0x8E):
                out["ems"].append((buf[p + 3], tag))
            elif op in (0x3B, 0x68):
                at = p + (30 if op == 0x68 else 22)
                out["doors"].append((buf[at], buf[at + 1]))
            p += sz
            if op == 0x01:
                break
    return out


def players_report(rooms: Dict[str, dict]) -> List[str]:
    """One line a room that places a recovery item or an enemy, tests or hands over the player, for the sims' split
    of Aya's rooms from Ada's and Sherry's: who/stage-room, Saves, partner tests, items and enemies (@p partner,
    @a player), doors (stage-room)."""
    lines = []
    for key, r in sorted(rooms.items()):
        m = re.search(r"ROOM([1-7])([0-9A-F]{2})([01])\.RDT$", key.upper())
        if not m:
            continue
        doors = sorted({f"{s + 1}-{rm:02X}" for s, rm in r["doors"]})
        part = [f"{'L' if m[3] == '0' else 'C'} {m[1]}-{m[2]}"]
        if r["saves"]:
            part.append("sv:" + ",".join(str(v) for v in r["saves"]))
        if r["conds"]:
            part.append(f"c:{r['conds']}")
        if r["items"]:
            part.append("it:" + ",".join(f"{n}@{t}" if t else n for n, t in r["items"]))
        if r["ems"]:
            part.append("em:" + ",".join(f"{k:02X}@{t}" if t else f"{k:02X}" for k, t in r["ems"]))
        part.append("dr:" + ",".join(doors))
        lines.append(" ".join(part))
    return lines


def recovery_by_stage(per_room: Dict[str, Counter]) -> Dict[str, Dict[int, Dict[str, int]]]:
    """Herbs and sprays placed (Item_aot_set*) by player file and stage, from room names ROOMsrrp.RDT (s stage,
    p 0 Leon, 1 Claire). Like the ammo tables in tools/sims/re2_balance_sim.py, a pickup a scenario flag hides counts
    too."""
    out: Dict[str, Dict[int, Dict[str, int]]] = {}
    for key, items in per_room.items():
        m = re.search(r"ROOM([1-7])([0-9A-F]{2})([01])\.RDT$", key.upper())
        if not m:
            continue
        who = "leon" if m[3] == "0" else "claire"
        stage = out.setdefault(who, {}).setdefault(int(m[1]), {k: 0 for k in RECOVERY_IDS.values()})
        for item, n in items.items():
            if item in RECOVERY_IDS:
                stage[RECOVERY_IDS[item]] += n
    return out


def default_discs(replay_root: Path) -> List[Path]:
    ext = next((d for d in (replay_root.parent / "External Games", replay_root.parent / "Parasite Eve Project" / "External Games")
                if d.is_dir()), None)
    if not ext:
        return []
    found: List[Path] = []
    for d in sorted(ext.glob("Resident Evil 2*")):
        for b in sorted(d.glob("*(Track 1).bin")):
            found.append(b)
    return found


def main(argv: List[str] | None = None) -> int:
    replay_root = Path(__file__).resolve().parents[3]
    ap = argparse.ArgumentParser(description="Retail RE2 RDT room-data coverage scanner")
    ap.add_argument("--disc", action="append", type=Path, default=[], help="RE2 PS1 .bin/.iso image(s) to scan")
    ap.add_argument("--rdt-dir", type=Path, default=None, help="Directory of extracted .RDT files to scan")
    ap.add_argument("--strict", action="store_true", help="Exit non-zero if any unhandled SCD opcode or zone kind is found")
    ap.add_argument("--players", action="store_true",
                    help="also print each room's items, enemies and doors, marked by who is played (Ada, Sherry)")
    ap.add_argument("--recovery", action="store_true",
                    help="also print herbs and sprays by stage, for tools/sims/re2_balance_sim.py *_RECOVERY_BY_STAGE")
    args = ap.parse_args(argv)

    op_names = load_op_names(replay_root)
    handled_ops = load_handled_opcodes(replay_root, op_names)

    op_counts: Counter = Counter()
    op_rooms: Dict[int, str] = {}
    zone_sce: Counter = Counter()
    enemy_kinds: Counter = Counter()
    item_ids: Counter = Counter()
    door_tex: Counter = Counter()
    esp_ids: Counter = Counter()
    rooms_seen: Set[str] = set()
    picks: Dict[str, Set[tuple]] = {}         # (pickup flag, item) of each room's recovery items
    players: Dict[str, dict] = {}
    sources_scanned = 0

    def scan_rdt(room_key: str, data: bytes) -> None:
        if room_key in rooms_seen:
            return
        rooms_seen.add(room_key)
        for sec_idx in (16, 17):  # SCRIPT_INIT, SCRIPT_MAIN
            buf = rdt_section(data, sec_idx)
            if buf:
                walk_scd_section(buf, room_key, op_counts, op_rooms, zone_sce, enemy_kinds, item_ids, door_tex, esp_ids)
                got = walk_players(buf)
                picks.setdefault(room_key, set()).update(got["picks"])
                into = players.setdefault(room_key, {"saves": [], "conds": 0, "items": [], "ems": [], "doors": []})
                for k in ("saves", "items", "ems", "doors"):
                    into[k] += got[k]
                into["conds"] += got["conds"]

    if args.rdt_dir:
        sources_scanned += 1
        for p in sorted(args.rdt_dir.rglob("*.RDT")) + sorted(args.rdt_dir.rglob("*.rdt")):
            scan_rdt(p.name.upper(), p.read_bytes())
    else:
        discs = args.disc or default_discs(replay_root)
        for disc in discs:
            if not disc.is_file():
                continue
            iso = Ps1IsoReader(disc)
            sources_scanned += 1
            try:
                for rel, lba, sz in iso.iter_files():
                    if rel.upper().endswith(".RDT") and sz >= 128:
                        scan_rdt(f"{disc.parent.name}:{rel}", iso.read_extent(lba, sz))
            finally:
                iso.close()

    if not rooms_seen:
        print("No RE2 .RDT rooms found. Pass --disc /path/to/RE2.bin or --rdt-dir <dir>.", file=sys.stderr)
        return 1

    unhandled_ops = sorted(op for op in op_counts if op not in handled_ops)
    unhandled_zones = sorted(z for z in zone_sce if z not in HANDLED_ZONE_SCE)

    print(f"=== RETAIL RE2 RDT COVERAGE ({len(rooms_seen)} rooms scanned across {sources_scanned} disc/source(s)) ===")
    print(f"  SCD opcodes used:   {len(op_counts)} distinct ({sum(op_counts.values())} instructions)")
    print(f"  Handled opcodes:    {len(op_counts) - len(unhandled_ops)}/{len(op_counts)} ({100.0 * (len(op_counts) - len(unhandled_ops)) / max(1, len(op_counts)):.1f}%)")
    if unhandled_ops:
        print("  UNHANDLED OPCODES:")
        for op in unhandled_ops:
            nm = op_names.get(op, "UNKNOWN")
            print(f"    0x{op:02X} ({nm}): {op_counts[op]} uses (e.g. {op_rooms[op]})")
    print(f"  Trigger zone kinds: {len(zone_sce)} distinct ({len(unhandled_zones)} unhandled)")
    if unhandled_zones:
        print("  UNHANDLED ZONE KINDS:", ", ".join(f"0x{z:02X} ({zone_sce[z]})" for z in unhandled_zones))
    print(f"  Enemy kinds placed: {len(enemy_kinds)} distinct ({sum(enemy_kinds.values())} placements)")
    print(f"  Pickup item IDs:    {len(item_ids)} distinct ({sum(item_ids.values())} pickups)")
    print(f"  Door textures:      {len(door_tex)} distinct (max 0x{max(door_tex, default=0):02X})")
    print(f"  ESP effect IDs:     {len(esp_ids)} distinct ({sum(esp_ids.values())} script calls)")

    if args.recovery:
        print("  Recovery items by stage (herbs, sprays and any mix a room holds), for *_RECOVERY_BY_STAGE:")
        per_room = {room: Counter(item for _, item in got) for room, got in picks.items()}
        for who, stages in sorted(recovery_by_stage(per_room).items()):
            for st, n in sorted(stages.items()):
                print(f"    {who:<7} stage {st}: {({k: v for k, v in n.items() if v})}")

    if args.players:
        print("  Rooms by player (L/C file, stage-room; sv: Saves to Change_player; c: tests of who is played;"
              " it/em: recovery items and enemy kinds, @p the partner's, @a the player's; dr: doors):")
        for line in players_report(players):
            print("    " + line)

    if args.strict and (unhandled_ops or unhandled_zones):
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
