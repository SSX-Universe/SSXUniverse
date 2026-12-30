#pragma once

#include "ssx/rhi/command_list.h"
#include "ssx/rhi/types.h"

#include <memory>

namespace ssx::rhi {

// A rendering device bound to one window.
//
// Threading: single-threaded for now. All calls come from the thread that created the device.
//
// Lifetime: Destroy* calls are safe at any time; the backend delays the real release until
// the GPU has finished with the resource.
// What a frame asked of the graphics card, counted as it is recorded (SDL_GPU has no timers of the card's own to add). A CPU
// rasteriser counts the same calls.
struct FrameStats {
  u32 passes = 0;
  u32 draws = 0;
  u64 vertices = 0;       // that the draws go through: indices, where there are any
  u64 uploadedBytes = 0;  // to buffers and textures
};

class Device {
public:
  virtual ~Device() = default;

  virtual Backend GetBackend() const = 0;
  // Underlying API, e.g. "vulkan" or "direct3d12" for SdlGpu; the backend name otherwise.
  virtual const char* GetDriverName() const = 0;
  virtual const char* GetAdapterName() const = 0;
  // Which bytecode CreateShader expects on this device.
  virtual ShaderFormat GetShaderFormat() const = 0;

  // --- Resources ---
  virtual BufferHandle CreateBuffer(const BufferDesc& desc) = 0;
  virtual void DestroyBuffer(BufferHandle buffer) = 0;

  virtual bool SupportsFormat(Format format) const = 0;  // for a texture that is sampled
  virtual TextureHandle CreateTexture(const TextureDesc& desc) = 0;
  virtual void DestroyTexture(TextureHandle texture) = 0;
  // Uploads pixels (tightly packed). Takes effect before any frame submitted afterwards.
  // Intended for loading and the glyph atlas, not per-frame streaming.
  virtual void UpdateTexture(TextureHandle texture, const TextureRegion& region, const void* data, size_t size) = 0;

  virtual SamplerHandle CreateSampler(const SamplerDesc& desc) = 0;
  virtual void DestroySampler(SamplerHandle sampler) = 0;
  // How many samples samplers with `sharpAtAnAngle` take at most along a surface seen at an angle, 1 to 16; 1 is none of it.
  // Any time; handles stay as they are. Does nothing on a card that can't. SDL_GPU: enable_anisotropy, max_anisotropy. A CPU
  // rasteriser averages that many samples along the longer side of a pixel's footprint, or leaves it out.
  virtual void SetAnisotropy(u32 samples) = 0;

  virtual ShaderHandle CreateShader(const ShaderDesc& desc) = 0;
  virtual void DestroyShader(ShaderHandle shader) = 0;

  virtual PipelineHandle CreateGraphicsPipeline(const GraphicsPipelineDesc& desc) = 0;
  virtual void DestroyPipeline(PipelineHandle pipeline) = 0;

  // --- Frames ---
  virtual Format GetBackbufferFormat() const = 0;
  virtual void GetBackbufferSize(u32& width, u32& height) const = 0;
  // Tell the device the window's pixel size changed. Cheap to call every frame.
  virtual void Resize(u32 width, u32 height) = 0;

  // VSync on waits for the display's refresh. Off presents as soon as possible, falling
  // back to vsync if the driver or display cannot do otherwise. Cheap to call every frame.
  virtual void SetVSync(bool enabled) = 0;
  virtual bool GetVSync() const = 0;

  // Returns nullptr when nothing can be drawn this frame (window minimised). Skip
  // rendering and try again next iteration.
  virtual CommandList* BeginFrame() = 0;
  // Submits the recorded work and presents.
  virtual void EndFrame() = 0;
  // Of the last frame that ended, with what was uploaded to textures since the one before.
  virtual const FrameStats& GetFrameStats() const = 0;

  // Asks for a CPU copy of the next frame. Call it before that frame's BeginFrame (a backend may
  // render a captured frame differently). Retrieve it with TakeCapturedFrame after its EndFrame. Used for screenshots and,
  // later, golden-image tests.
  virtual void CaptureNextFrame() = 0;
  virtual bool TakeCapturedFrame(ImageData& out) = 0;
};

// Returns nullptr on failure (the reason is logged).
std::unique_ptr<Device> CreateDevice(const DeviceDesc& desc);

}  // namespace ssx::rhi
