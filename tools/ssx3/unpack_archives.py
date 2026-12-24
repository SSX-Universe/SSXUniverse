"""Copies the files of an SSX 3 install with its BIG archives unpacked into folders, to try the game on.

    python tools/ssx3/unpack_archives.py <install>/files <new folder>

DATA/CHAR/MDLPS2.BIG becomes the folder DATA/CHAR/MDLPS2 with the archive's files in it, as docs/plans/ssx3-bigless-install.md
has it; files packed with RefPack are stored unpacked. Everything else is copied as it is. The install itself is only read.
The importer will do this by itself later; until then this is how the port's reading of such folders is tested.

Archive format as in games/common/src/ea_big.cpp, RefPack as in games/common/src/ea_refpack.cpp.
"""

import argparse
import concurrent.futures
import mmap
import os
import shutil
import struct
import sys

NOT_IN_A_NAME = set('*?:<>"|')


def refpack_size(data):
    """How long RefPack data is once unpacked, or None if it is not RefPack."""
    if len(data) < 5 or data[1] != 0xFB or data[0] & 0x3E != 0x10:
        return None
    wide = 4 if data[0] & 0x80 else 3
    start = 2 + (wide if data[0] & 0x01 else 0)
    return int.from_bytes(data[start:start + wide], "big")


def refpack_unpack(data):
    size = refpack_size(data)
    wide = 4 if data[0] & 0x80 else 3
    pos = 2 + wide * (2 if data[0] & 0x01 else 1)
    out = bytearray()
    while True:
        a = data[pos]
        if a < 0x80:
            b = data[pos + 1]
            pos += 2
            literal, length, distance = a & 3, ((a >> 2) & 7) + 3, ((a & 0x60) << 3) + b + 1
        elif a < 0xC0:
            b, c = data[pos + 1], data[pos + 2]
            pos += 3
            literal, length, distance = b >> 6, (a & 0x3F) + 4, ((b & 0x3F) << 8) + c + 1
        elif a < 0xE0:
            b, c, d = data[pos + 1], data[pos + 2], data[pos + 3]
            pos += 4
            literal, length = a & 3, ((a & 0x0C) << 6) + d + 5
            distance = ((a & 0x10) << 12) + (b << 8) + c + 1
        else:
            pos += 1
            literal = (a & 0x1F) * 4 + 4 if a < 0xFC else a & 3
            length = distance = 0
        out += data[pos:pos + literal]
        pos += literal
        if a >= 0xFC:
            break
        if length:
            start = len(out) - distance
            if start < 0:
                raise ValueError("RefPack data points before its start")
            if distance >= length:
                out += out[start:start + length]
            else:
                piece = bytes(out[start:])
                out += (piece * (length // distance + 1))[:length]
    if len(out) != size:
        raise ValueError(f"RefPack data gave {len(out)} bytes instead of {size}")
    return bytes(out)


def members(archive):
    """The (name, offset, size) of everything in a BIGF or BIG4 archive."""
    count = struct.unpack(">I", archive[8:12])[0]
    pos = 16
    for _ in range(count):
        offset, size = struct.unpack(">II", archive[pos:pos + 8])
        end = archive.find(b"\0", pos + 8)
        yield archive[pos + 8:end].decode("latin-1"), offset, size
        pos = end + 1


def unpack(source, folder):
    """Unpacks one archive. Returns how many files were written, how many of them were compressed, and what was left out."""
    os.makedirs(folder, exist_ok=True)
    written, packed, left_out, seen = 0, 0, [], set()
    with open(source, "rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as archive:
        for name, offset, size in members(archive):
            parts = [part for part in name.replace("\\", "/").split("/") if part]
            key = "/".join(parts).lower()
            if size == 0 and NOT_IN_A_NAME & set(name):
                left_out.append(name)  # an empty "*.ssh": what its wildcard found when the disc was made, nothing
                continue
            if not parts or ".." in parts or NOT_IN_A_NAME & set(name) or offset + size > len(archive):
                raise ValueError(f"{source}: cannot unpack {name!r}")
            if key in seen:
                left_out.append(name)  # the game finds the first of a name
                continue
            seen.add(key)
            data = archive[offset:offset + size]
            if refpack_size(data) is not None:
                data = refpack_unpack(data)
                packed += 1
            target = os.path.join(folder, *parts)
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, "xb") as out:
                out.write(data)
            written += 1
    return written, packed, left_out


def main():
    parser = argparse.ArgumentParser(description="Copy an SSX 3 install's files with the BIG archives unpacked into folders.")
    parser.add_argument("files", help="an install's files folder")
    parser.add_argument("out", help="the folder to make; it must not exist yet")
    args = parser.parse_args()
    if os.path.exists(args.out):
        sys.exit(f"{args.out} exists already")

    archives = []
    for folder, _, names in os.walk(args.files):
        target = os.path.join(args.out, os.path.relpath(folder, args.files))
        os.makedirs(target, exist_ok=True)
        for name in names:
            source = os.path.join(folder, name)
            stem, extension = os.path.splitext(name)
            if extension.lower() != ".big":
                shutil.copyfile(source, os.path.join(target, name))
                continue
            if any(other.lower() == stem.lower() for other in os.listdir(folder)):
                sys.exit(f"{source}: there is something called {stem} beside it already")
            archives.append((source, os.path.join(target, stem)))

    archives.sort(key=lambda archive: -os.path.getsize(archive[0]))
    total = 0
    with concurrent.futures.ProcessPoolExecutor(max_workers=max(1, (os.cpu_count() or 2) // 2)) as pool:
        for (source, _), (written, packed, left_out) in zip(archives, pool.map(unpack, *zip(*archives))):
            total += written
            note = f", left out {', '.join(left_out)}" if left_out else ""
            print(f"{os.path.relpath(source, args.files)}: {written} files, {packed} of them compressed{note}")
    print(f"{len(archives)} archives, {total} files")


if __name__ == "__main__":
    main()
