#!/usr/bin/env python3
"""The installer of the system this runs on, on made-up games in a temporary folder.
   python3 tests/installer_test.py"""
import os, platform, shutil, subprocess, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SYSTEM = platform.system()
PLUGIN = {"Windows": "re_play.dll", "Darwin": "re_play.dylib"}.get(SYSTEM, "re_play.so")
EXE = {"Windows": "parasite-eve-pc.exe", "Darwin": "Parasite Eve.app/Contents/MacOS/Parasite Eve"}.get(SYSTEM, "parasite-eve-pc")
RECORD = "mods/.installed/sirebacon__re-play.ver"
SWITCHES = {"mods.native=1", "Manage mods/All mods=1"}


class Case:
    def __init__(self, base, name, exe=b"\0Allow native mods\0", portable=None):
        self.dir = base / name
        self.home, self.game, self.pack = self.dir / "home", self.dir / "the game", self.dir / "RE-Play zip"
        for d in (self.home, self.pack, (self.game / EXE).parent):
            d.mkdir(parents=True)
        (self.game / EXE).write_bytes(exe)
        if portable == "userdata":
            (self.game / "userdata").mkdir()
        if portable == "portable.txt":
            (self.game / "portable.txt").touch()
        for f in ("install.sh", "install.ps1", "Install RE-Play.cmd"):
            shutil.copy(ROOT / "installer" / f, self.pack)
        shutil.copy(ROOT / "VERSION", self.pack)
        for f in (PLUGIN, "resident-evil.pemod"):
            (self.pack / f).write_bytes(b"new " + f.encode())
        if portable:
            self.data = self.game / "userdata"
        elif SYSTEM == "Windows":
            self.data = self.home / "Parasite Eve"
        elif SYSTEM == "Darwin":
            self.data = self.home / "Library/Application Support/Parasite Eve"
        else:
            self.data = self.home / ".config/parasite-eve"

    def run(self, *args, answers=None, pack=None):
        env = {k: v for k, v in os.environ.items() if k not in ("PE_CONFIG_HOME", "XDG_CONFIG_HOME")}
        env.update(HOME=str(self.home), APPDATA=str(self.home))
        pack = pack or self.pack
        if SYSTEM == "Windows":
            names = {"--game": "-Game", "--discs": "-Discs", "--yes": "-Yes"}
            cmd = [str(pack / "Install RE-Play.cmd")] + [names.get(a, a) for a in args]
        else:
            cmd = ["sh", str(pack / "install.sh"), *args]
        r = subprocess.run(cmd, env=env, input=answers or "", capture_output=True, text=True, timeout=120)
        return r.returncode, r.stdout + r.stderr

    def lines(self, name):
        p = self.data / name
        return p.read_text(encoding="utf-8").splitlines() if p.exists() else []

    def ini(self):
        return self.lines("pe_mods.ini")

    def installed(self):
        return all((self.data / "mods" / f).exists() and (self.data / "mods" / f).read_bytes() == b"new " + f.encode()
                   for f in (PLUGIN, "resident-evil.pemod"))


def check(ok, what, out=""):
    if not ok:
        raise SystemExit(f"FAILED: {what}\n{out}")
    print("ok:", what)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp).resolve()
        for where in (None, "userdata", "portable.txt"):
            c = Case(base, f"case {where}", portable=where)
            discs = c.dir / "my discs"
            discs.mkdir()
            code, out = c.run("--game", str(c.game), "--discs", str(discs), "--yes")
            check(code == 0 and c.installed(), f"installs where the game looks ({where or 'standard folder'})", out)
            check(c.lines(RECORD) == ["v" + (ROOT / "VERSION").read_text().strip()], "PE sees the release tag", out)
            check(set(c.ini()) == SWITCHES, "both switches are on", out)
            check(c.lines("import/folders.txt") == [str(discs)], "the disc folder is added", out)
            code, out = c.run("--game", str(c.game), "--discs", str(discs), "--yes")
            check(code == 0 and len(c.lines("import/folders.txt")) == 1 and len(c.ini()) == 2,
                  "a second run adds nothing twice", out)

        c = Case(base, "manual update", portable="userdata")
        record = c.data / RECORD
        record.parent.mkdir(parents=True)
        record.write_text("v0.1.0\n")
        (c.pack / "VERSION").write_text("0.2.0\n")
        code, out = c.run("--game", str(c.game), "--yes")
        check(code == 0 and c.installed() and c.lines(RECORD) == ["v0.2.0"], "updates the old version record", out)
        (c.pack / "VERSION").write_text("invalid tag\n")
        code, out = c.run("--game", str(c.game), "--yes")
        check(code == 1 and c.lines(RECORD) == ["v0.2.0"], "rejects invalid metadata before updating", out)

        c = Case(base, "settings kept", portable="userdata")
        (c.data / "pe_mods.ini").write_text("# Mods panel settings (page/label=value)\nmods.native=0\n"
                                            "Cheats/God mode=1\nManage mods/All mods=0\n")
        code, out = c.run("--game", str(c.game), "--yes")
        check(code == 0 and c.ini()[0].startswith("#") and "Cheats/God mode=1" in c.ini() and SWITCHES <= set(c.ini())
              and len(c.ini()) == 4, "the player's other settings stay", out)

        c = Case(base, "says no", portable="userdata")
        code, out = c.run("--game", str(c.game), answers="n\n\n\n")
        check(code == 0 and c.installed() and not c.ini() and "Allow native mods, and restart" in out,
              "no leaves the switches off and says where they are", out)

        c = Case(base, "asked", portable="userdata")
        discs = c.dir / "my discs"
        discs.mkdir()
        code, out = c.run(answers=f'"{c.game}"\ny\n"{discs}"\n\n')
        check(code == 0 and c.installed() and SWITCHES <= set(c.ini()) and c.lines("import/folders.txt") == [str(discs)],
              "folders dropped on the window, in quotes, are used", out)

        c = Case(base, "beside", portable="userdata")
        pack = c.game / "RE-Play"
        shutil.copytree(c.pack, pack)
        code, out = c.run("--yes", pack=pack)
        check(code == 0 and c.installed(), "unpacked in the game's folder, it finds the game", out)

        c = Case(base, "too old", exe=b"an older game", portable="userdata")
        code, out = c.run("--game", str(c.game), "--yes")
        check(code == 1 and "0.18 or newer" in out and not c.installed(), "a game without native mods is refused", out)

        if SYSTEM == "Linux":
            def elf(machine, rest=b""):
                return b"\x7fELF" + bytes(14) + bytes([machine, 0]) + rest
            x86, arm = 0x3E, 0xB7
            for ours, theirs, zip_name in ((x86, x86, None), (arm, arm, None), (x86, arm, "-linux-arm64."), (arm, x86, "-linux."),
                                           (arm, 0xF3, "no RE-Play for your game's processor")):
                c = Case(base, f"processors {ours} {theirs}", exe=elf(theirs, b"\0Allow native mods\0"), portable="userdata")
                (c.pack / PLUGIN).write_bytes(elf(ours))
                code, out = c.run("--game", str(c.game), "--yes")
                there = (c.data / "mods" / PLUGIN).exists()
                if zip_name:
                    check(code == 1 and zip_name in out and not there, f"a plugin for another processor is refused ({ours:#x} in {theirs:#x})", out)
                else:
                    check(code == 0 and there, f"a plugin for the game's processor is installed ({ours:#x})", out)

        c = Case(base, "no game")
        code, out = c.run("--game", str(c.home), "--yes")
        check(code == 1 and "isn't in" in out, "a folder without the game is refused", out)

        c = Case(base, "half a zip", portable="userdata")
        (c.pack / "resident-evil.pemod").unlink()
        code, out = c.run("--game", str(c.game), "--yes")
        check(code == 1 and not (c.data / "mods").exists(), "half a zip installs nothing", out)


if __name__ == "__main__":
    main()
