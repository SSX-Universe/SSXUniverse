"""Names the call sites in an SSX 3 memory check.

Run the game with --game-option=memory_check=true, play two or more events from the front end, and pass the log and
the module that ran. llvm-symbolizer comes from the same LLVM the module is built with.

    python tools/ssx3/memory_report.py run.log build/windows-msvc-debug/app/modules/ssx3game.dll --llvm <LLVM>/bin
"""
import argparse
import os
import re
import shutil
import subprocess


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log")
    ap.add_argument("module")
    ap.add_argument("--llvm", help="LLVM's bin folder (default: the PATH)")
    args = ap.parse_args()
    tool = shutil.which("llvm-symbolizer", path=args.llvm) if args.llvm else shutil.which("llvm-symbolizer")
    if not tool:
        ap.error("llvm-symbolizer not found; pass --llvm")
    names = {}

    def name(address):
        if address not in names:
            # One byte back: a return address can be the next line's.
            out = subprocess.run([tool, "--obj=" + args.module, "--relative-address", hex(int(address, 16) - 1)],
                                 capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout.splitlines()
            frames = [f"{out[i].split('(')[0]} ({os.path.basename(out[i + 1].strip())})"
                      for i in range(0, len(out) - 1, 2) if out[i]]
            names[address] = " <- ".join(frames) or address
        return names[address]

    with open(args.log, encoding="utf-8", errors="replace") as log:
        for line in log:
            m = re.search(r"memory check: (\+.*), from(.*)", line)
            if m:
                print(m.group(1))
                for address in m.group(2).split():
                    if address != "0":
                        print("    " + name(address))
            elif "memory: " in line or "dynamic heap:" in line:
                print(line.strip())


if __name__ == "__main__":
    main()
