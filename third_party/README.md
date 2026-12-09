# Third-party components

Every dependency is pinned. Add new ones only with a stated reason and a licence check (see AGENTS.md).

| Component | Version | Licence | How it is brought in | Used for |
|-----------|---------|---------|----------------------|----------|
| [SDL3](https://github.com/libsdl-org/SDL) | tag `release-3.4.20` | zlib | Fetched by CMake at configure time (`cmake/Dependencies.cmake`), built as a static library | Platform layer (windows, input, gamepads) and, through SDL_GPU, rendering on Vulkan, Direct3D 12 and Metal |
| [stb_truetype.h, stb_image_write.h](https://github.com/nothings/stb) | commit `6b5799bae8a1fe3792691ef4b72ae26434c3e799` | Public domain / MIT | Vendored in `third_party/stb/` | Glyph rasterisation; PNG screenshots |
| [SSX-Library](https://github.com/GlitcherOG/SSX-Library) | commit `2284c864b7065dc6d977220c8cdb309baa6a98c3` | GPL-3.0 | Git submodule at `third_party/SSX-Library` (not built; C#) | Reference for SSX file formats; ported code names its source files (`games/common/`) |
| [Barlow Condensed](https://github.com/google/fonts/tree/main/ofl/barlowcondensed) (Regular, SemiBold, Bold) | google/fonts commit `06bfe0d62a98375cb09c942fa18e68bd32cff057` | SIL Open Font License 1.1 (`assets/fonts/OFL.txt`) | Vendored in `assets/fonts/` | Launcher UI text |

Build-time tools that are **not** vendored and must be installed by the developer:

- **Vulkan SDK** (tested with 1.4.357.0): only for `dxc` (HLSL to SPIR-V and signed DXIL) and the Vulkan validation layer used by SDL_GPU's debug mode. No Vulkan library is linked.
- **Visual Studio** with the C++ workload (tested with Visual Studio 18, MSVC 14.51). Its bundled CMake and Ninja are used.

Nothing here contains game data.
