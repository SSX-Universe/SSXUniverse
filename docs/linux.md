# The Linux version

One download for every x64 Linux, the Steam Deck included: an AppImage, which is a single file that is made executable and started. Players of the first test builds, which were a folder, put it beside their `Data` folder.

## What it needs of the system

- glibc 2.35 or later: Ubuntu 22.04, Linux Mint 21, Debian 12, Fedora 36, SteamOS and Arch, and everything newer. A program needs a system at least as new as the one it was built on, so it is built against the files of Ubuntu 22.04, whatever the machine that builds it has.
- libcurl and OpenSSL 3, which stay the system's own, so that they are kept safe with it and know its certificates. With a libcurl before 7.85 (Ubuntu 22.04's is 7.81) `engine/platform/src/http.cpp` sets which protocols are allowed by the older options.
- A Vulkan driver. Windows, sound and controllers go through SDL, which looks for what the system has as it runs.

Not covered: ARM, systems without glibc (Alpine) or with their libraries elsewhere (NixOS).

## Building it

On Ubuntu or Debian (WSL does), with clang 23, CMake, Ninja, `dxc` and `mksquashfs`:

```sh
python3 tools/linux/make_sysroot.py ~/ssxu-sysroot
cmake -S . -B build/linux-release -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/linux-sysroot.cmake -DSSX_SYSROOT=$HOME/ssxu-sysroot -DSSX_LLVM_DIR=/usr/lib/llvm-23/bin -DCMAKE_BUILD_TYPE=Release
ninja -C build/linux-release
python3 tools/release/make_appimage.py build/linux-release/app 0.0.7 out
```

- `make_sysroot.py` unpacks the packages that `tools/linux/sysroot.lock` lists, by their SHA-256, into a folder; nothing is installed. `--pin` writes that list anew from Ubuntu's signed lists. The C++ library is GCC 13's build for 22.04 by the Ubuntu toolchain team, as 22.04's own has no `std::format`; it is linked into the program and the modules.
- `make_appimage.py` strips the files, refuses any that need a newer glibc or name a folder of the PC they were built on, and leaves the unstripped ones in `symbols-<version>`, to read crash reports with. They aren't handed out.
- A plain build without the toolchain file (AGENTS.md, Commands) is for working on it: it runs where it was built and on newer systems.

The tests can be run with the old system's own libraries, which is the nearest thing to that system without having one:

```sh
R=~/ssxu-sysroot/lib/x86_64-linux-gnu; $R/ld-linux-x86-64.so.2 --library-path $R build/linux-release/tests/ssx_tests
```

## In an AppImage

- What is in it is read-only and lies in a folder of its own each time: `GetBasePath` is that folder, where the game modules are. `GetExecutablePath` is the AppImage itself, for starting it again and for updates, and `GetAppImagePath` says whether there is one.
- `portable.ini` is in it, so games, saves and settings are in `Data` beside the AppImage (`PortableDataPath()`).
- Its beginning is the AppImage project's runtime, which needs no FUSE library, only the system's `fusermount3` or `fusermount`. Where those are missing, `--appimage-extract-and-run` still starts it.

## Updates

As on Windows (ADR 0011): one `update.json`, signed once, has a package for each system, and a version takes the one for its own. The Linux one is

```json
{"platform": "linux-x64", "url": "https://…/SSX-Universe-0.0.7-x86_64.AppImage", "size": 1, "sha256": "…",
 "files": [{"path": "SSX-Universe.AppImage", "size": 1, "sha256": "…"}]}
```

with the same size and hash twice, which is how the game knows that the download is the program itself and not a zip. The file keeps the name it has on the player's computer, whatever that is, so a Steam shortcut goes on working. Only an AppImage looks for updates, not a build of one's own.
