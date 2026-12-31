# ADR 0009: SSX (2000) decomp integration

- **Status:** Accepted (2026-12-27): the project owner asked for the port to start. The decomp has been under GPL-3.0 since its commit `73fdb8e7` (2026-12-27), as ADR 0003 asks.

## Context

- The decomp, `GlitcherOG/SSXOGDecomp` (private), builds NTSC-U `SLUS_200.95`, the version `games/ssx` installs. Nearly every function matches retail, and all of the game's data is defined.
- It is SSX Tricky's engine a year younger: over half of its lines are in Tricky's decomp too, and 265 of its 426 files have the same path (`docs/plans/ssx-port.md`).
- It is still changing, and must stay an exact match of the original.

## Decision

The route of ADR 0005 and ADR 0007: a native module built from the decomp with clang, with a shim of its own, no emulation.

- `upstream/ssx` (a clone, never committed), pinned by `games/ssx/decomp/upstream.lock`; prepared by `tools/ssx` into `build/ssx/src/game` with `port.patch`; built by `games/ssx/module` into `app/modules/ssxgame.dll` (on Linux `libssxgame.so`; ADR 0005 has what differs there, and `missing_symbols.txt` may only name variables).
- The port (`games/ssx/port`) starts from copies of SSX Tricky's files. A file moves to `games/common/port` once both games build from it unchanged.
- Changes to the game's files are under `#ifdef SSX1_PORT` or marked `PORT`. What is wrong in the decomp goes to its maintainers, never into its repository from here.

## Alternatives considered

- Starting from SSX 3's port: further away in the front end, the renderer and the sound.
- Waiting until the decomp is finished: moving to a newer commit is a matter of the lock file and the patch, so there was nothing to wait for.

## Consequences

- What Tricky's port learns helps here and the other way round, but fixes have to be made twice until files are shared.
- Structures that look like Tricky's may differ in size, offset or meaning: the product of two matrices takes its factors the other way round, for one.

## The menus' brightness

The menus' textures and the fonts stop at 128, half of what a screen can show, and the original lights them at exactly 1.0, so its menus are half as bright as its films and loading pictures. That is how the game is meant to look, so the port keeps it (the project owner, 2026-12-27). The option "Double HUD and menu brightness" (`bright_menus`, off by default) doubles the colours of every texture of the HUD, the menus and the text, which brings them to a screen's full range.
