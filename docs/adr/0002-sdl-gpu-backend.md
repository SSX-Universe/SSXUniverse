# ADR 0002: SDL_GPU as the GPU backend, behind our RHI

- **Status:** Accepted (2026-12-07). Replaces the "Graphics API" and "Backends" rows of ADR 0001.
- **Decided by:** project owner, after comparing a hand-written Vulkan backend with SDL3's GPU API.

## Context

The first renderer was a hand-written Vulkan backend (about 1,100 lines) behind our own RHI. The plan was to add Direct3D 12 and a software backend later, and Metal for macOS after that. SDL3, which the platform layer already uses, ships SDL_GPU: a modern explicit GPU API with Vulkan, Direct3D 12 and Metal drivers, plus console drivers through SDL's console ports. Only the launcher UI draws so far, so changing course now is cheap.

## Decision

- **SDL_GPU is the GPU backend.** It covers Vulkan, Direct3D 12 and Metal. The hand-written Vulkan backend is removed once SDL_GPU renders identically.
- **Our RHI stays.** Everything above it (renderer, UI, launcher, games) still draws only through `ssx::rhi`. The RHI is reshaped to match SDL_GPU so the backend is a thin translation:
  - textures and samplers are bound together ("combined"), per stage, by slot
  - small per-draw data is pushed as uniform data by slot (no descriptor sets or push constants)
  - buffers are GPU-only and filled with explicit uploads recorded before a render pass
  - shaders declare their sampler and uniform-buffer counts
  - vertex shaders can also read storage buffers, by slot (added 2026-12-23 for models moved by bones): SDL_GPU binds them as graphics storage buffers (`SDL_BindGPUVertexStorageBuffers`), and a CPU rasteriser reads the same memory by index
- **A software backend sits beside SDL_GPU behind the same RHI**, for machines without a usable GPU API and as a deterministic test reference. It is not built yet.
- **The player can choose the GPU driver** (Auto, Vulkan, Direct3D 12) in Graphics settings; it applies at the next start.
- **Shaders:** one HLSL source, compiled by DXC to SPIR-V (Vulkan) and DXIL (Direct3D 12), with bindings in SDL_GPU's documented layout. MSL for Metal is added with the macOS port (SDL_shadercross or SPIRV-Cross).
- **Layer rule amendment:** SDL_GPU calls and types are allowed only in `engine/rhi/src/sdlgpu/`, as Vulkan types were only allowed in the Vulkan backend. The platform layer passes the window to the RHI as an opaque pointer in `SurfaceInfo`.

## Alternatives considered

- **Keep the hand-written Vulkan backend and write D3D12 and Metal backends ourselves.** Full control, but three backends to write and maintain for features the launcher and PS2-era games do not need.
- **Use SDL_GPU directly, without our RHI.** Less code, but leaves no place for a software backend and no way back to a native backend if SDL_GPU's feature set proves too small.
- **SDL_Renderer (SDL's 2D renderer).** Too limited for the games.

## Consequences

- Direct3D 12 and Metal come from SDL instead of from us. Console reach follows SDL's console ports.
- **Feature ceiling.** SDL_GPU deliberately has no geometry or tessellation shaders and no bindless resources. That should be enough for the PS2-era titles and likely for SSX (2012), but it is unproven until that game's renderer is understood. If it falls short, a native backend can return behind the same RHI.
- We depend on SDL for GPU memory, synchronisation and resource lifetime, and on its debug mode for validation (it enables the Vulkan validation layer and the D3D12 debug layer).
- Each shader ships in one format per driver; the build produces SPIR-V and DXIL.
- The software backend is still ours to write; until then a machine with no working GPU driver gets a clear error, not a fallback.
