#!/usr/bin/env python3
"""Makes the zip each player downloads, from the built files in <build>:
   installer/package.py <build>      -> <build>/RE-Play-<version>-{windows,linux,linux-arm64,macos}.zip
<build> has resident-evil.pemod, and each system's plugin in re-play-<system>/, as the plugin workflow names them."""
import sys, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SYSTEMS = {     # the plugin, then the installer's files: (file here, its name in the zip, can be run)
    "windows": ("re_play.dll", [("Install RE-Play.cmd", "Install RE-Play.cmd", False), ("install.ps1", "install.ps1", False)]),
    "linux": ("re_play.so", [("install.sh", "install.sh", True)]),
    "linux-arm64": ("re_play.so", [("install.sh", "install.sh", True)]),
    "macos": ("re_play.dylib", [("install.sh", "Install RE-Play.command", True)]),
}


def main(build):
    version = (ROOT / "VERSION").read_text().strip()
    for system, (plugin, scripts) in SYSTEMS.items():
        name = f"RE-Play-{version}-{system}"
        with zipfile.ZipFile(build / f"{name}.zip", "w", zipfile.ZIP_DEFLATED) as z:
            def add(path, to, run=False, text=False):
                data = path.read_bytes()
                if text and system == "windows":
                    data = data.replace(b"\n", b"\r\n")
                info = zipfile.ZipInfo.from_file(path, f"{name}/{to}")
                info.create_system, info.compress_type = 3, zipfile.ZIP_DEFLATED     # 3: with Unix permissions
                info.external_attr = (0o100755 if run else 0o100644) << 16
                z.writestr(info, data)
            add(build / f"re-play-{system}" / plugin, plugin)
            add(build / "resident-evil.pemod", "resident-evil.pemod")
            for path, to, run in scripts:
                add(HERE / path, to, run, text=True)
            add(ROOT / "VERSION", "VERSION")
            add(HERE / "README.txt", "README.txt", text=True)
            for f in ("LICENSE", "NOTICES.md"):
                add(ROOT / f, f)
        print(build / f"{name}.zip")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    main(Path(sys.argv[1]))
