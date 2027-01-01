#!/usr/bin/env python3
"""Makes the AppImage of SSX Universe that players on Linux get (docs/linux.md).

    python3 tools/release/make_appimage.py <the build's app folder> <version> <out folder>

An AppImage is one file: a small program (the AppImage project's runtime, fetched once and held against its hash) that opens
the read-only disk image behind it and starts what is in there. portable.ini goes in, so that games, saves and settings stay
in Data beside the file, as with the zip for Windows. What the program was before it was stripped is left in <out
folder>/symbols-<version>, to read crash reports with: keep it, but don't hand it out.

Needs mksquashfs (squashfs-tools) and llvm-strip or strip. Refuses files that hold paths or keys of the PC they were built on.
"""

import hashlib
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request

MODULES = ("ssx3game", "ssxgame", "trickygame")
PORTABLE = "With this file here, SSX Universe keeps games, saves and settings in the Data folder beside the AppImage.\n"
RUNTIME = "https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64"
RUNTIME_SHA256 = "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"
OLDEST_GLIBC = (2, 35)  # what systems it is meant for have (tools/linux/make_sysroot.py)
PRIVATE = re.compile(rb"/home/[a-z]|/mnt/[a-z]/|-----BEGIN|AKIA[0-9A-Z]{16}")
DESKTOP = """[Desktop Entry]
Type=Application
Name=SSX Universe
Comment=Launcher for the SSX games
Exec=AppRun %f
Icon=ssx-universe
Categories=Game;
Terminal=false
"""


def runtime() -> bytes:
    path = pathlib.Path(os.environ.get("XDG_CACHE_HOME", pathlib.Path.home() / ".cache")) / f"appimage-runtime-{RUNTIME_SHA256[:16]}"
    if not path.is_file():
        with urllib.request.urlopen(RUNTIME, timeout=60) as answer:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(answer.read())
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != RUNTIME_SHA256:
        path.unlink()
        sys.exit("The AppImage runtime isn't the one it should be")
    return data


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    app, version, out = pathlib.Path(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3])
    source = pathlib.Path(__file__).resolve().parents[2]
    programs = ["SSX Universe"] + [f"modules/lib{m}.so" for m in MODULES]
    symbols = out / f"symbols-{version}"
    strip = shutil.which("llvm-strip") or shutil.which("strip") or sys.exit("strip is missing")

    with tempfile.TemporaryDirectory() as temporary:
        folder = pathlib.Path(temporary, "AppDir")
        for name in programs:
            for to in (folder, symbols):
                (to / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(app / name, to / name)
            subprocess.run([strip, "--strip-all", folder / name], check=True)
            (folder / name).chmod(0o755)
        (folder / "AppRun").symlink_to("SSX Universe")
        (folder / "ssx-universe.desktop").write_text(DESKTOP)
        shutil.copy(source / "assets/icon/ssx_universe.png", folder / "ssx-universe.png")
        (folder / ".DirIcon").symlink_to("ssx-universe.png")
        shutil.copy(source / "LICENSE", folder / "LICENSE.txt")
        (folder / "portable.ini").write_text(PORTABLE)
        shutil.copy(source / "recomplauncher.json", folder / "recomplauncher.json")  # docs/recomplauncher.md

        if f"{version} (".encode() not in (folder / "SSX Universe").read_bytes():
            print(f"The program isn't version {version}")
            return 1
        for name in programs:
            content = (folder / name).read_bytes()
            if found := PRIVATE.search(content):
                print(f"{name} holds something of the PC it was built on: {content[found.start():found.start() + 80]!r}")
                return 1
            for needs in re.findall(rb"GLIBC_(\d+)\.(\d+)", content):
                if tuple(map(int, needs)) > OLDEST_GLIBC:
                    print(f"{name} needs glibc {b'.'.join(needs).decode()}: build it with cmake/linux-sysroot.cmake")
                    return 1

        image = pathlib.Path(temporary, "image")
        subprocess.run(["mksquashfs", folder, image, "-quiet", "-no-progress", "-root-owned", "-noappend", "-comp", "zstd", "-Xcompression-level", "19"],
                       check=True, stdout=subprocess.DEVNULL)
        path = out / f"SSX-Universe-{version}-x86_64.AppImage"
        path.write_bytes(runtime() + image.read_bytes())
        path.chmod(0o755)
    whole = path.read_bytes()
    print(f"{path}: {len(whole)} bytes, SHA-256 {hashlib.sha256(whole).hexdigest()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
