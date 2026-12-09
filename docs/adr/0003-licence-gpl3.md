# ADR 0003: Licence the project under GPL-3.0

- **Status:** Accepted (2026-12-08).
- **Decided by:** project owner.

## Context

The project's licence was an open Phase 0 decision. SSX-Library (GlitcherOG, GPL-3.0), a C# library that reads the SSX games' file formats, is the best existing reference for those formats. The first need was decoding the PS2 shape textures (`.SSH`) to extract logos at install time. C# cannot be compiled into the C++ engine, so its code is ported; a port of GPL-3.0 code makes the project a derivative work.

## Decision

- **SSX Universe is licensed under the GNU General Public License v3.0** (`LICENSE`).
- **SSX-Library is a git submodule** at `third_party/SSX-Library`, pinned to a commit, as the reference for ported format code.
- Ported code lives with the games (`games/common/` for formats shared by several titles, such as `ea_shape.*`) and names the SSX-Library files it came from in its header comment.

## Alternatives considered

- **Write format code independently** without reading SSX-Library, keeping the licence open. Slower and duplicates work already done in SSX-Library.
- **Run the C# library as an install-time helper or host .NET in-process.** Adds a runtime dependency and does not work on consoles.

## Consequences

- Anyone distributing SSX Universe must provide its source under GPL-3.0.
- Current dependencies are compatible: SDL3 (zlib), stb (public domain / MIT), Barlow Condensed (SIL OFL 1.1, bundled as a font).
- New dependencies must be GPL-3.0 compatible.
- Game data is unaffected: it is never part of the project and stays in the player's own library.
