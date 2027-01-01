#!/usr/bin/env python3
"""Puts together the system files of Ubuntu 22.04 that the Linux version is built against (docs/linux.md).

A program for Linux runs where the system is as new as the one it was built on, or newer. So it is built on any machine, but
with the headers and libraries of an old one: these. Nothing is installed: the packages are only unpacked into a folder.

    python3 tools/linux/make_sysroot.py ~/ssxu-sysroot            # fetches what sysroot.lock lists, checked by its hashes
    python3 tools/linux/make_sysroot.py --pin                     # writes sysroot.lock anew, from Ubuntu's signed lists

Needs Ubuntu or Debian (apt, dpkg-deb), and gpgv with Ubuntu's keys for --pin.
"""

import argparse
import gzip
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

LOCK = Path(__file__).with_name("sysroot.lock")
UBUNTU = "http://archive.ubuntu.com/ubuntu/"
# GCC 13's C++ library for 22.04, from the Ubuntu toolchain team: 22.04's own is too old for C++20's std::format.
TOOLCHAIN = "https://ppa.launchpadcontent.net/ubuntu-toolchain-r/test/ubuntu/"
APT_HELPER = "/usr/lib/apt/apt-helper"
KEYS = "/usr/share/keyrings/ubuntu-archive-keyring.gpg"

# What the program and SDL are compiled with. All but the C library, libcurl and libcrypto is only looked for as it runs.
WANTED = """libc6-dev libssl-dev libcurl4-openssl-dev zlib1g-dev
    libx11-dev libxext-dev libxcursor-dev libxi-dev libxrandr-dev libxfixes-dev libxss-dev libxtst-dev
    libwayland-dev libxkbcommon-dev libdecor-0-dev libegl-dev libgl-dev libgles-dev
    libasound2-dev libpulse-dev libudev-dev libdbus-1-dev libdrm-dev""".split()
TOOLCHAIN_WANTED = ["libstdc++-13-dev"]
# Programs and the like, which building against the files doesn't need.
SKIPPED = re.compile(r"^(perl.*|python3.*|dpkg.*|debconf.*|libpam.*|adduser|bash|passwd|dbus|dconf.*|systemd.*|gcc.*|cpp.*|binutils.*|"
                     r"pkg-config|libgl1-mesa-dri|libllvm.*|libc-dev-bin|rpcsvc-proto|tzdata|x11-common|sensible-utils|file|init-.*|"
                     r"libglib2.0-(dev-)?(bin|data)|libasan.*|libtsan.*|libhwasan.*|liblsan.*|libubsan.*|.*-doc|openssl|ca-certificates|krb5-.*)$")
# The options of a newer libcurl by name; the program does without them where it runs with 22.04's (engine/platform/src/http.cpp).
HEADERS_FROM = ("noble", "libcurl4-openssl-dev")


def fetch(url: str) -> bytes:
    with urllib.request.urlopen(url, timeout=60) as answer:
        return answer.read()


def packages(data: bytes) -> dict:
    out = {}
    for block in gzip.decompress(data).decode("utf-8").split("\n\n"):
        fields = dict(re.findall(r"^([A-Za-z0-9-]+): (.*)$", block, re.M))
        if fields.get("Package"):
            out[fields["Package"]] = fields
    return out


def ubuntu_packages(release: str) -> dict:
    """The lists of a release, held against its signature."""
    with tempfile.TemporaryDirectory() as folder:
        signed, plain = Path(folder, "InRelease"), Path(folder, "Release")
        signed.write_bytes(fetch(f"{UBUNTU}dists/{release}/InRelease"))
        subprocess.run(["gpgv", "--quiet", "--keyring", KEYS, "--output", plain, signed], check=True, stderr=subprocess.DEVNULL)
        text = plain.read_text()
    hashes = dict((name, digest) for digest, name in re.findall(r"^ ([0-9a-f]{64}) +\d+ (\S+)$", text, re.M))
    out = {}
    for part in ("universe", "main"):
        name = f"{part}/binary-amd64/Packages.gz"
        data = fetch(f"{UBUNTU}dists/{release}/{name}")
        if hashlib.sha256(data).hexdigest() != hashes[name]:
            sys.exit(f"{name} of {release} isn't what was signed")
        out.update(packages(data))
    return out


def pin() -> None:
    known = ubuntu_packages("jammy")
    provided = {}
    for name, fields in known.items():
        for other in re.findall(r"([a-z0-9][a-z0-9+.-]+)", re.sub(r"\([^)]*\)", "", fields.get("Provides", ""))):
            provided.setdefault(other, name)
    toolchain = packages(fetch(TOOLCHAIN + "dists/jammy/main/binary-amd64/Packages.gz"))
    lines, seen = [], set()

    def add(fields: dict, base: str, what: str = "all") -> None:
        lines.append(f"{fields['SHA256']} {what} {base}{fields['Filename']}")

    waiting = [(name, False) for name in WANTED] + [(name, True) for name in TOOLCHAIN_WANTED]
    while waiting:
        name, newer = waiting.pop(0)
        if name not in known and name not in toolchain:
            name = provided.get(name, name)
        if name in seen or SKIPPED.match(name):
            continue
        seen.add(name)
        # Only the C++ library's own files are the newer ones; what the program meets on a 22.04 stays 22.04's.
        own = newer and re.match(r"^lib(stdc\+\+|gcc)-13-dev$", name)
        fields = toolchain[name] if own else known.get(name)
        if not fields:
            print(f"left out: {name}")
            continue
        add(fields, TOOLCHAIN if own else UBUNTU)
        for need in filter(None, (fields.get("Depends", "") + "," + fields.get("Pre-Depends", "")).split(",")):
            waiting.append((re.split(r"[ (:|]", need.strip())[0], bool(own)))
    add(ubuntu_packages(HEADERS_FROM[0])[HEADERS_FROM[1]], UBUNTU, "headers")
    LOCK.write_text("# Written by make_sysroot.py --pin: SHA-256, what of it is used, address.\n" + "\n".join(lines) + "\n")
    print(f"{len(lines)} packages in {LOCK}")


def make(folder: Path) -> None:
    lock = LOCK.read_bytes()
    mark = folder / "made-from"
    if mark.is_file() and mark.read_text() == hashlib.sha256(lock).hexdigest():
        return print(f"{folder} is up to date")
    if folder.exists() and any(folder.iterdir()) and not mark.exists():
        sys.exit(f"{folder} isn't empty, and not one of these")
    cache = Path(os.environ.get("XDG_CACHE_HOME", Path.home() / ".cache")) / "ssx-universe-sysroot"
    cache.mkdir(parents=True, exist_ok=True)
    entries = [line.split() for line in lock.decode().splitlines() if line and not line.startswith("#")]

    def get(entry: list) -> Path:
        digest, _, url = entry
        path = cache / f"{digest}.deb"
        if not path.is_file():
            # apt's own downloader, which Ubuntu's servers are there for. It holds the file against the hash.
            part = path.with_suffix(".part")
            subprocess.run([APT_HELPER, "download-file", url, part, f"SHA256:{digest}"], check=True, stdout=subprocess.DEVNULL)
            part.rename(path)
        return path

    with ThreadPoolExecutor(4) as pool:
        files = list(pool.map(get, entries))
    fresh = folder.with_name(folder.name + ".new")
    shutil.rmtree(fresh, ignore_errors=True)
    # As on the real thing: the C library's own folders are only other names for those in /usr.
    for name in ("lib", "lib64", "bin", "sbin"):
        (fresh / "usr" / name).mkdir(parents=True)
        (fresh / name).symlink_to("usr/" + name)
    for entry, path in zip(entries, files):
        unpack = subprocess.Popen(["dpkg-deb", "--fsys-tarfile", path], stdout=subprocess.PIPE)
        only = ["--wildcards", "./usr/include/*"] if entry[1] == "headers" else []
        subprocess.run(["tar", "-x", "--keep-directory-symlink", "--no-same-owner", "-C", fresh, *only], stdin=unpack.stdout, check=True)
        if unpack.wait():
            sys.exit(f"{path} can't be unpacked")
    # Links that name a place on the real thing would lead into this machine's own files.
    for at, folders, names in os.walk(fresh):
        for name in folders + names:
            link = Path(at, name)
            if link.is_symlink() and os.readlink(link).startswith("/"):
                target = fresh / os.readlink(link).lstrip("/")
                link.unlink()
                link.symlink_to(os.path.relpath(target, at))
    (fresh / "made-from").write_text(hashlib.sha256(lock).hexdigest())
    if folder.exists():
        shutil.rmtree(folder)
    fresh.rename(folder)
    print(f"{folder}: {len(files)} packages")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", nargs="?", type=Path)
    parser.add_argument("--pin", action="store_true")
    options = parser.parse_args()
    if options.pin:
        pin()
    if options.folder:
        make(options.folder.expanduser().absolute())
    elif not options.pin:
        parser.error("which folder?")


if __name__ == "__main__":
    main()
