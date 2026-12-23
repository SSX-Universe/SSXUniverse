# Plan: build SSX 3 from source code alone

What SSX Universe does once the decomp defines all of its data, as asked for in
[ssx3-decomp-data-plan.md](ssx3-decomp-data-plan.md).

- **Status:** done on 2026-12-23. The build finds LLVM by itself; the official LLVM 23.1.7 (winget `LLVM.LLVM`, in `C:\Program Files\LLVM`) builds a module that gives the same race checks. [ADR 0005](../adr/0005-decomp-integration.md) is updated.
- **Goal:** `ssx3game.dll` builds from this repository, the decomp's source and a C++ compiler. No `SLUS_207.72`, no
  `retail_overrides.txt`, nothing from the SSX3AR folder.

| Needed to build today | Afterwards |
| --- | --- |
| The decomp clone | Still needed: it is the source |
| `SLUS_207.72` from an installed SSX 3 | Gone |
| `upstream/ssx3-port/retail_overrides.txt` | Gone |
| LLVM from SSX3AR's folder | Any suitable clang, found by itself |

Playing still needs the player's own SSX 3, as now.

## Can start now

### 1. Move to a current decomp commit

The pinned commit is 207 behind. Catching up early means less to sort out at the end, and shows the decomp early
whether its new definitions suit a native build.

1. Before anything else, copy `retail_overrides.txt` somewhere safe. It is the only copy, and it is needed until step 4.
2. Record the "race check" lines of a few seeded races (`quick_race_ai=1`), to compare with later.
3. Change `upstream.lock`, run `prepare.py --force`, and resolve conflicts in `port.patch`. It touches 518 files, and
   variables have been renamed since, so expect this to be the biggest part of the work.
4. Drop overrides for whatever the decomp defines by now.

### 2. Find the compiler without SSX3AR

`SSX_LLVM_DIR` stays as the way to choose one. When it isn't set, look for Visual Studio's own clang (an optional part
of its installer, not installed on this computer), then for LLVM's usual install folder.

The module has only been built with clang 23. Build it with Visual Studio's version, and compare the races before
relying on it. Set a lowest version from what works. Microsoft's compiler isn't an option: the decomp relies on GCC
behaviour (ADR 0005).

## Once the decomp is complete

### 3. Take the finished commit and prove the data is the same

1. Pin the commit the decomp hands over.
2. Run `gen_retail_data.py` one last time. It should find nothing to define; anything it still writes goes back to the
   decomp as a list.
3. For the variables it used to write, compare the decomp's values with the old generated ones. The two builds should
   not differ in any value.

### 4. Remove the executable from the build

- `tools/ssx3/prepare.py`: remove the retail data step, `--elf`, `--overrides`, and both from the stamp.
- Delete `tools/ssx3/gen_retail_data.py` and `games/ssx3/decomp/retail_symbols.txt`.
- `games/ssx3/CMakeLists.txt`: remove `SSX3_RETAIL_ELF`, the search in the game library and the "install SSX 3 first"
  message.
- Data that is still missing then stops the link with its name. Nothing may fill it in quietly.

SSX Online also reads tables from `SLUS_207.72`, but from the player's install while it runs. That isn't part of the
build and stays.

### 5. Check it from nothing

In a fresh clone, with the game library, the overrides file and the SSX3AR folder out of its reach:

- the module builds, in debug and release;
- all tests pass;
- the seeded races give the same "race check" lines as before;
- screenshots of the menus, the HUD (one player and split screen), the pause menu and the map match, on Vulkan and on
  Direct3D 12. These use most of the tables that moved;
- movies play.

### 6. Update the docs

ADR 0005 (source pipeline, toolchain and consequences), the Commands section of `AGENTS.md`, the README, and this plan's
status. Then delete the local overrides file, after asking the owner.

## Decisions for the owner

- **How the decomp's source gets here.** Cloning it by hand works, and so would a git submodule, which ADR 0005 turned
  down. The decomp's repository is private, so nobody without access to it can build the module either way.
- **Game data in the built module.** `ssx3game.dll` has the game's tables and strings in it today and still would. If
  that is a concern for sharing builds, the other way is to read the tables from the player's install at start, which is
  more work and doesn't need the decomp's help.

## What could go wrong

- **Renamed variables** break `port.patch` in many places at once. Step 1 takes that early, apart from the data change.
- **Definitions right for the PS2 but not here:** pointers kept in 32 bits, or tables of bytes with pointers in them. The
  decomp's plan asks for real types; the rest goes in `port.patch`, as such changes do now.
- **Another clang version** could change floating-point results slightly. The seeded races show it.
