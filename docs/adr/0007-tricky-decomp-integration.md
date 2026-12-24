# ADR 0007: SSX Tricky decomp integration

- **Status:** Draft (2026-12-24). Only the context (step 0 of `docs/plans/tricky-port.md`) is filled in. The route is the project owner's call and isn't decided.

## Context

### The decomp

- [SSXTrickyDecomp](https://github.com/GlitcherOG/SSXTrickyDecomp), cloned to `upstream/tricky` (gitignored), first pin `7ef5797863003def35b5e1966a97e061b115d47e`. Its maintainers say that commit links to a byte-identical `SLUS_203.26`, the NTSC-U PS2 version the importer already identifies.
- EA's code: 8,130 of 8,281 functions match (98.18%, 91.72% by size), 128 partial, 23 not started (the decomp's `MATCHING.md`). About 7 KB of 620 KB of data has no proven owner yet and is taken from the retail file.
- Each function keeps its `INCLUDE_ASM` line with the C++ under `#ifdef SKIP_ASM`; a PC build defines `SKIP_ASM`. Partial functions come along as C++ but aren't proved equal: suspects when something misbehaves. The 23 not-started ones have no body, so they are missing symbols the port has to supply.
- Stays assembly on purpose: 287 Sony SDK functions and 138 compiler runtime and C library ones (the port replaces these anyway, as SSX 3's does), plus 30 of EA's written by hand in assembly, which the port has to write in C++.
- Compilers: EE GCC 2.95 (991111b) for the game, SN 2.95.3 v1.14 for EA's library. Older than SSX 3's; expect GCC 2.95 habits (old vtables, 32-bit pointers, 128-bit types).
- Licence: GPL-3.0, but files inherited from the upstream project it grew from were published without a licence. **To settle with the owner before any of it is built or shipped with this project.**
- Still changing: `.rodata` borders, include orders, some names, a few functions, file names under `src/_Unknown`. So: stay on the pin, keep `port.patch` small, move rarely, when the decomp's maintainers say it has settled. Nothing goes back to the decomp repository, and no Sony SDK content goes anywhere.

### Compared with SSX 3

- 427 C++ units (166,000 lines) against SSX 3's 1,078. 182 have the same path in both trees: the memory manager (`mem/`), EA's realcore (files, BIG archives, RefPack, timers, threads), the sound library (`snd/`), shapes, paths, collision (`intersect/`), the renderer's PS2 layer (`render/ps2graphicsman`, `bxps2tex`, `bxps2ds`, `dmautil`), input, AI, replays. Same names don't prove same code: compare function by function before sharing anything.
- Folders only Tricky has: `_Unknown`, `gamesock`, `libgcc`, `math`, `sce`, `video`. SSX 3 has many that Tricky lacks (online, world painter, scripting, the newer engine parts).
- Like SSX 3, it drives the PS2's GS through DMA packets (`cGSPacket`), so the graphics shim's approach (turning GS and VU work into `SsxGfxFrame` commands) should carry over in shape, if not in code.

### Does it compile with clang?

A syntax check of every unit with clang 23 (`-DSKIP_ASM`, gnu++98, no conversion at all) passed 197 of 424. Almost all the failures are what SSX 3's `convert_decomp.py` already deals with:

- MIPS inline assembly (418 errors, plus 20 unknown registers): to be replaced with C++ or port functions.
- `operator new` declared with a 32-bit size (196): the PS2's `size_t`.
- About 30 others (undeclared names, overloads, casts) to look at one by one.

So a native build looks feasible on the same route as SSX 3's. Nothing has been linked or run.

## Decision

Not made. Proposed, for the owner: the same route as SSX 3 (ADR 0005), a native module built from the decomp with its own shim in `games/tricky/port`, no emulation; source pipeline in `tools/tricky` and `games/tricky/decomp`; built into `build/tricky` so it never blocks SSX 3's builds.

## Alternatives considered

To be written with the decision.

## Consequences

To be written with the decision.
