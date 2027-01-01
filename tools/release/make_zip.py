"""Makes the zip of SSX Universe that players get, from a build with SSX_RELEASE_BUILD on (docs/adr/0011-self-update.md).

    python tools/release/make_zip.py <the build's app folder> <version> <out folder>

portable.ini goes in, so that games, saves and settings stay in Data beside the program. Updates never list it: whoever
has a copy without one keeps theirs in the usual folders. Refuses files that hold paths or keys of the PC they were built on.
"""

import hashlib
import pathlib
import re
import sys
import zipfile

MODULES = ("ssx3game", "ssxgame", "trickygame")
PORTABLE = "With this file here, SSX Universe keeps games, saves and settings in the Data folder beside it.\r\n"
PRIVATE = re.compile(rb"(?i)[a-z]:[\\/]users[\\/]|visual studio projects|-----BEGIN|AKIA[0-9A-Z]{16}")


def main() -> int:
    if len(sys.argv) != 4:
        print(__doc__)
        return 2
    app, version, out = pathlib.Path(sys.argv[1]), sys.argv[2], pathlib.Path(sys.argv[3])
    source = pathlib.Path(__file__).resolve().parents[2]
    files = {"SSX Universe.exe": app / "SSX Universe.exe", "LICENSE.txt": source / "LICENSE"}
    files["recomplauncher.json"] = source / "recomplauncher.json"  # docs/recomplauncher.md
    files.update({f"modules/{m}.dll": app / "modules" / f"{m}.dll" for m in MODULES})
    data = {name: path.read_bytes() for name, path in files.items()}
    data["portable.ini"] = PORTABLE.encode()

    program = data["SSX Universe.exe"]
    if f"{version} (".encode() not in program:
        print(f"The program isn't version {version}")
        return 1
    tester = re.search(re.escape(version).encode() + rb" \([0-9a-f]+\+?\) dev", program)  # may be handed out by hand, without updates
    if b"/v1/update/" not in program and not tester:
        print("The program looks for no updates: SSX_UPDATE_FROM and SSX_UPDATE_KEY weren't set")
        return 1
    for name, content in data.items():
        if found := PRIVATE.search(content):
            print(f"{name} holds something of the PC it was built on: {found.group()!r}")
            return 1

    out.mkdir(parents=True, exist_ok=True)
    path = out / f"SSX-Universe-{version}-windows-x64.zip"
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, content in data.items():
            z.writestr(name, content)
    whole = path.read_bytes()
    print(f"{path}: {len(whole)} bytes, SHA-256 {hashlib.sha256(whole).hexdigest()}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
