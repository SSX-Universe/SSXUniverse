# Third-party components

Every dependency is pinned, but for the system's own libraries on Linux (below). Add new ones only with a stated reason and a licence check (see AGENTS.md).

| Component | Version | Licence | How it is brought in | Used for |
|-----------|---------|---------|----------------------|----------|
| [SDL3](https://github.com/libsdl-org/SDL) | tag `release-3.4.20` | zlib | Fetched by CMake at configure time (`cmake/Dependencies.cmake`), with one fix to its Direct3D 12 backend (`cmake/PatchSdl.cmake`), built as a static library | Platform layer (windows, input, gamepads) and, through SDL_GPU, rendering on Vulkan, Direct3D 12 and Metal |
| [miniz](https://github.com/richgel999/miniz) (`miniz.h`) | 1.15, as in SDL 3.4.20 (`src/video/miniz.h`) | Public domain | Vendored in `third_party/miniz/`; its switches at the top leave out its own zip archives | Unpacking mods (zip), and packing converted ones |
| [stb_truetype.h, stb_image_write.h](https://github.com/nothings/stb) | commit `6b5799bae8a1fe3792691ef4b72ae26434c3e799` | Public domain / MIT | Vendored in `third_party/stb/` | Glyph rasterisation; PNG screenshots |
| [SSX-Library](https://github.com/GlitcherOG/SSX-Library) | commit `2284c864b7065dc6d977220c8cdb309baa6a98c3` | GPL-3.0 | Git submodule at `third_party/SSX-Library` (not built; C#) | Reference for SSX file formats; ported code names its source files (`games/common/`). Its MicroTalk decoder comes from vgmstream (ISC; the notice is in `games/common/src/ea_microtalk.cpp`) |
| [Barlow Condensed](https://github.com/google/fonts/tree/main/ofl/barlowcondensed) (Regular, SemiBold, Bold) | google/fonts commit `06bfe0d62a98375cb09c942fa18e68bd32cff057` | SIL Open Font License 1.1 (`assets/fonts/OFL.txt`) | Vendored in `assets/fonts/` | Launcher UI text |

From the system, on Linux only, and so not pinned: they are linked to as shared libraries and never shipped, so that the system keeps them safe and they know its certificates. Building needs their headers (`libcurl-devel` and `openssl-devel` on Fedora).

- **[libcurl](https://curl.se/libcurl/)** (headers of 7.88 or later; runs with 7.81 and later, tested with 7.81.0, 8.5.0 and 8.15.0; curl licence, like MIT): web requests, as WinHTTP does them on Windows. Linux has no client of its own for them, and SDL has none.
- **[OpenSSL's libcrypto](https://openssl-library.org/)** (3.0 or later; tested with 3.0.2 and 3.5.4; Apache-2.0, which goes with GPL-3.0): the signature of updates and what `platform::Protect` keeps, as BCrypt and DPAPI do it on Windows.

Game sources and port code (ADR 0005):

- **[SSX3Decomp](https://github.com/GlitcherOG/SSX3Decomp)**: pinned in `games/ssx3/decomp/upstream.lock`, cloned by the developer into `upstream/ssx3` (gitignored, never committed or vendored). Its code is licensed under GPL-3.0 (decomp commit `ab757bbbe`, after the one pinned), by its owner, who is also this project's.
- **SSXOGDecomp** (`https://github.com/GlitcherOG/SSXOGDecomp`): pinned in `games/ssx/decomp/upstream.lock`, cloned into `upstream/ssx` the same way. Its code is licensed under GPL-3.0 (since decomp commit `73fdb8e7`), by its owner, who is also this project's.
- **SSX3AR** (the project owner's Meta Quest port of the decomp, not published): its desktop port layer is copied into `games/ssx3/port` (its `port/core`, `vfs`, `sce`, `include` and `game`, without the OpenGL and AR parts), its edits to the game's files are `games/ssx3/decomp/port.patch`, and its preparation scripts are in `tools/ssx3`. Brought in at its owner's request. It has no licence file; the owner still needs to state its licence (GPL-3.0 or compatible, ADR 0003).

Build-time tools that are **not** vendored and must be installed by the developer:

- **Vulkan SDK** (tested with 1.4.357.0): only for `dxc` (HLSL to SPIR-V and signed DXIL) and the Vulkan validation layer used by SDL_GPU's debug mode. No Vulkan library is linked.
- **[AppImage runtime](https://github.com/AppImage/type2-runtime)** 20251108 (MIT; it has libfuse in it, LGPL-2.1, squashfuse, zstd and others with licences like MIT's), only for the Linux download: `tools/release/make_appimage.py` fetches it, held against its SHA-256, and puts it in front of our files as the program that opens them. Our own program isn't linked to any of it.
- **Ubuntu 22.04's packages and the Ubuntu toolchain team's GCC 13** (`tools/linux/sysroot.lock`, each by its SHA-256), only to build that download against. Of them only GCC's C++ library goes into the program (GPL-3.0 with the runtime library exception), as it does from any compiler.
- **LLVM** (clang, lld; tested with 23.1.7), only to build game modules from decomps (`SSX_LLVM_DIR`).
- **Python 3** (tested with 3.13), only to prepare the SSX 3 sources (`tools/ssx3`).
- **Visual Studio** with the C++ workload (tested with Visual Studio 18, MSVC 14.52). Its bundled CMake and Ninja are used.

Nothing here contains game data.
