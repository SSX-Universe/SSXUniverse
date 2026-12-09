# ADR 0001: Initial stack for the first vertical slice

- **Status:** Provisional. Used to build the first launcher screen. Revisit in ROADMAP Phase 0 after the SSX 3 decomp audit.
- **Date:** 2026-11-22

## Context

The first goal was a visible, in-engine launcher UI on Vulkan, with a platform layer and RHI that other backends and ports can slot behind. The decomp audit (ROADMAP Phase 0) has not happened yet, so nothing here is final.

## Decisions (working defaults)

| Area | Choice | Notes |
|------|--------|-------|
| Language | C++20 | The host API at the game boundary stays C-compatible (see AGENTS.md). Revisit once the decomp's language and global-state needs are known |
| Build | CMake 3.25+ with presets, Ninja on Windows | Layer dependencies are enforced by target links and per-target include directories |
| Platform layer | Own small interface, SDL3 as the first backend | SDL types are confined to `engine/platform/src/sdl/` and two small files beside it |
| Window to surface | `SurfaceInfo` (opaque native handles) passed from the platform layer to the RHI | Keeps SDL out of the RHI and Vulkan out of the platform layer. Win32 only so far |
| Graphics API | ~~Vulkan first, 1.2 baseline with `VK_KHR_dynamic_rendering`~~ | **Superseded by ADR 0002:** SDL_GPU (Vulkan, Direct3D 12, Metal) |
| RHI shape | Opaque generation-checked handles, command list, pipeline objects, ~~bind-group layouts, per-frame indexing~~ (binding model **superseded by ADR 0002**: combined samplers, pushed uniforms, explicit uploads) | v0 limits: CPU-writable persistently mapped buffers only, one allocation per resource, texture uploads stall the queue, one window, one queue |
| Backends | ~~Null (tests, CI) and Vulkan~~ | **Superseded by ADR 0002:** Null, SDL_GPU, and a software backend to come |
| Shaders | HLSL compiled by DXC to SPIR-V at build time (**now also DXIL**, ADR 0002) | One source language, so DXIL can come from the same files later. Slang is not ruled out |
| UI rendering | Immediate-mode canvas: SDF shapes and glyph quads in one pipeline | One draw call per clip rectangle. Colours blended in the swapchain's UNORM space |
| Text | stb_truetype, glyphs rasterised on demand into an R8 atlas | No shaping, kerning or bidirectional text yet. Needs revisiting for CJK and RTL |
| Tests | Tiny in-repo harness | A real framework is still an open decision |

## Alternatives considered

- **Qt, Electron or a web view for the launcher:** rejected by project rule. The launcher is in-engine.
- **SDL's own renderer:** rejected. It would hide the RHI boundary the project needs for D3D12 and software backends.
- **Vulkan 1.3 core:** simpler, but narrows hardware and MoltenVK support. The 1.2 baseline with the extension costs two function pointers.
- **GLSL with glslang:** fine for Vulkan alone, but HLSL gives a path to DXIL without a second shader language.

## Consequences

- Several hard-to-reverse choices (RHI binding model, shader language) are now baked into working code. Changing them later means touching every backend.
- The Vulkan backend is verified on one machine (NVIDIA, Windows) with validation enabled and clean. Nothing else has been tested.
- Linux, macOS and other surface types are stubs.
