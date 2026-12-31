// SDL_GPU backend of the RHI (docs/adr/0002-sdl-gpu-backend.md). SDL_GPU drives Vulkan,
// Direct3D 12 or Metal. SDL GPU types must not leak out of this file.
#include "ssx/core/assert.h"
#include "ssx/core/log.h"
#include "ssx/rhi/device.h"
#include "ssx/rhi/handle_pool.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <utility>
#include <cstring>
#include <string>
#include <vector>

namespace ssx::rhi {
namespace {

SDL_GPUTextureFormat ToSdl(Format f) {
  switch (f) {
    case Format::R8_Unorm: return SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    case Format::RGBA8_Unorm: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    case Format::BGRA8_Unorm: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case Format::D32_Float: return SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    case Format::BC7_Unorm: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
    default: return SDL_GPU_TEXTUREFORMAT_INVALID;
  }
}

SDL_GPUBlendFactor ToSdl(BlendFactor f) {
  switch (f) {
    case BlendFactor::Zero: return SDL_GPU_BLENDFACTOR_ZERO;
    case BlendFactor::One: return SDL_GPU_BLENDFACTOR_ONE;
    case BlendFactor::SrcColor: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case BlendFactor::OneMinusSrcColor: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case BlendFactor::DstColor: return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case BlendFactor::OneMinusDstColor: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case BlendFactor::SrcAlpha: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case BlendFactor::OneMinusSrcAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case BlendFactor::DstAlpha: return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case BlendFactor::OneMinusDstAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    case BlendFactor::Constant: return SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
    case BlendFactor::OneMinusConstant: return SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
  }
  return SDL_GPU_BLENDFACTOR_ONE;
}

SDL_GPUBlendOp ToSdl(BlendOp op) {
  switch (op) {
    case BlendOp::Add: return SDL_GPU_BLENDOP_ADD;
    case BlendOp::Subtract: return SDL_GPU_BLENDOP_SUBTRACT;
    case BlendOp::ReverseSubtract: return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    case BlendOp::Min: return SDL_GPU_BLENDOP_MIN;
    case BlendOp::Max: return SDL_GPU_BLENDOP_MAX;
  }
  return SDL_GPU_BLENDOP_ADD;
}

SDL_GPUCompareOp ToSdl(CompareOp op) {
  switch (op) {
    case CompareOp::Never: return SDL_GPU_COMPAREOP_NEVER;
    case CompareOp::Less: return SDL_GPU_COMPAREOP_LESS;
    case CompareOp::Equal: return SDL_GPU_COMPAREOP_EQUAL;
    case CompareOp::LessOrEqual: return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    case CompareOp::Greater: return SDL_GPU_COMPAREOP_GREATER;
    case CompareOp::NotEqual: return SDL_GPU_COMPAREOP_NOT_EQUAL;
    case CompareOp::GreaterOrEqual: return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    case CompareOp::Always: return SDL_GPU_COMPAREOP_ALWAYS;
  }
  return SDL_GPU_COMPAREOP_ALWAYS;
}

SDL_GPULoadOp ToSdl(LoadOp op) {
  switch (op) {
    case LoadOp::Load: return SDL_GPU_LOADOP_LOAD;
    case LoadOp::Clear: return SDL_GPU_LOADOP_CLEAR;
    case LoadOp::DontCare: return SDL_GPU_LOADOP_DONT_CARE;
  }
  return SDL_GPU_LOADOP_LOAD;
}

u32 BytesPerPixel(Format f) { return f == Format::R8_Unorm || f == Format::BC7_Unorm ? 1u : 4u; }  // D32_Float is 4 too

SDL_GPUVertexElementFormat ToSdl(VertexFormat f) {
  switch (f) {
    case VertexFormat::Float2: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
    case VertexFormat::Float3: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
    case VertexFormat::Float4: return SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4;
    case VertexFormat::UByte4_Unorm: return SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
  }
  return SDL_GPU_VERTEXELEMENTFORMAT_INVALID;
}

SDL_GPUFilter ToSdl(Filter f) { return f == Filter::Nearest ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR; }

SDL_GPUSamplerAddressMode ToSdl(AddressMode m) {
  return m == AddressMode::Repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
}

struct BufferRes {
  SDL_GPUBuffer* buffer = nullptr;
  u64 size = 0;
};
struct TextureRes {
  SDL_GPUTexture* texture = nullptr;
  u32 width = 0;
  u32 height = 0;
  Format format = Format::Undefined;
  u32 mipLevels = 1;
};
struct SamplerRes {
  SDL_GPUSampler* sampler = nullptr;
  SamplerDesc desc;  // without its name
};
struct ShaderRes {
  SDL_GPUShader* shader = nullptr;
};
struct PipelineRes {
  SDL_GPUGraphicsPipeline* pipeline = nullptr;
};

class SdlGpuDevice;

class SdlGpuCommandList final : public CommandList {
public:
  explicit SdlGpuCommandList(SdlGpuDevice& device) : device_(device) {}
  void Begin(SDL_GPUCommandBuffer* cmd) {
    cmd_ = cmd;
    pass_ = nullptr;
  }
  bool InPass() const { return pass_ != nullptr; }
  FrameStats stats;  // of the frame being recorded

  void UploadBuffer(BufferHandle buffer, u64 offset, const void* data, size_t size) override;
  void GenerateMipmaps(TextureHandle texture) override;
  void BeginRenderingBackbuffer(const ClearColor& clear) override;
  void BeginRendering(const RenderPassDesc& pass) override;
  void EndRendering() override;
  void SetViewport(float x, float y, float width, float height) override;
  void SetScissor(i32 x, i32 y, u32 width, u32 height) override;
  void SetPipeline(PipelineHandle pipeline) override;
  void SetBlendConstant(float r, float g, float b, float a) override;
  void SetVertexSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) override;
  void SetFragmentSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) override;
  void SetVertexStorageBuffers(u32 firstSlot, const BufferHandle* buffers, u32 count) override;
  void PushVertexUniforms(u32 slot, const void* data, u32 size) override;
  void PushFragmentUniforms(u32 slot, const void* data, u32 size) override;
  void SetVertexBuffer(BufferHandle buffer, u64 offset) override;
  void SetIndexBuffer(BufferHandle buffer, u64 offset, IndexType type) override;
  void DrawIndexed(u32 indexCount, u32 firstIndex, i32 vertexOffset) override;
  void Draw(u32 vertexCount, u32 firstVertex) override;

private:
  // What SDL calls them, until the next call.
  const SDL_GPUTextureSamplerBinding* Translate(const TextureSamplerBinding* bindings, u32 count);
  std::vector<SDL_GPUTextureSamplerBinding> translated_;

  SdlGpuDevice& device_;
  SDL_GPUCommandBuffer* cmd_ = nullptr;
  SDL_GPURenderPass* pass_ = nullptr;
};

class SdlGpuDevice final : public Device {
public:
  SdlGpuDevice() : commandList_(*this) {}
  ~SdlGpuDevice() override;
  bool Init(const DeviceDesc& desc);

  Backend GetBackend() const override { return Backend::SdlGpu; }
  const char* GetDriverName() const override { return driver_.c_str(); }
  const char* GetAdapterName() const override { return adapter_.c_str(); }
  ShaderFormat GetShaderFormat() const override { return shaderFormat_; }

  BufferHandle CreateBuffer(const BufferDesc& desc) override;
  void DestroyBuffer(BufferHandle h) override;
  TextureHandle CreateTexture(const TextureDesc& desc) override;
  void DestroyTexture(TextureHandle h) override;
  void UpdateTexture(TextureHandle h, const TextureRegion& region, const void* data, size_t size) override;
  bool SupportsFormat(Format format) const override;
  SamplerHandle CreateSampler(const SamplerDesc& desc) override;
  void DestroySampler(SamplerHandle h) override;
  void SetAnisotropy(u32 samples) override;
  SDL_GPUSampler* MakeSampler(const SamplerDesc& desc);
  ShaderHandle CreateShader(const ShaderDesc& desc) override;
  void DestroyShader(ShaderHandle h) override;
  PipelineHandle CreateGraphicsPipeline(const GraphicsPipelineDesc& desc) override;
  void DestroyPipeline(PipelineHandle h) override;

  Format GetBackbufferFormat() const override { return backbufferFormat_; }
  void GetBackbufferSize(u32& width, u32& height) const override {
    width = width_;
    height = height_;
  }
  // SDL resizes the swapchain itself when it acquires the next image.
  void Resize(u32 width, u32 height) override {
    if (!inFrame_) {
      width_ = width;
      height_ = height;
    }
  }
  void SetVSync(bool enabled) override;
  bool GetVSync() const override { return vsync_; }

  CommandList* BeginFrame() override;
  void EndFrame() override;
  const FrameStats& GetFrameStats() const override { return stats_; }
  void CaptureNextFrame() override { captureRequested_ = true; }
  bool TakeCapturedFrame(ImageData& out) override {
    if (!captureReady_) return false;
    out = std::move(captured_);
    captured_ = {};
    captureReady_ = false;
    return true;
  }

  // --- Internal, shared with SdlGpuCommandList ---
  SDL_GPUDevice* device_ = nullptr;
  SDL_Window* window_ = nullptr;
  SDL_GPUTexture* swapchainTexture_ = nullptr;
  bool offscreen_ = false;                    // DeviceDesc::offscreen
  SDL_GPUFence* offscreenFence_ = nullptr;    // the last offscreen frame, waited for before the next
  SDL_GPUTexture* renderTarget_ = nullptr;  // backbuffer or the capture texture
  HandlePool<BufferRes, BufferHandle> buffers_;
  HandlePool<TextureRes, TextureHandle> textures_;
  HandlePool<SamplerRes, SamplerHandle> samplers_;
  bool canAnisotropy_ = false;
  FrameStats stats_;
  u32 anisotropy_ = 1;
  HandlePool<ShaderRes, ShaderHandle> shaders_;
  HandlePool<PipelineRes, PipelineHandle> pipelines_;
  u32 width_ = 0;
  u32 height_ = 0;

  // A transfer buffer for buffer uploads, grown on demand. SDL "cycles" it (gives a fresh
  // backing store) whenever an earlier upload still uses it, so reuse never stalls.
  SDL_GPUTransferBuffer* uploadBuffer_ = nullptr;
  u32 uploadCapacity_ = 0;
  // Uploads up to a chunk's size share one, one after another. Each by itself would take a buffer as large as the largest
  // there ever was, as SDL has another ready for every one that a frame still in flight reads from.
  static constexpr u32 kUploadChunk = 2u << 20;
  SDL_GPUTransferBuffer* uploadChunk_ = nullptr;
  u32 uploadChunkUsed_ = kUploadChunk;

private:
  void ApplyPresentMode();
  SDL_GPUTexture* EnsureCaptureTexture(u32 width, u32 height);

  std::string driver_;
  std::string adapter_;
  ShaderFormat shaderFormat_ = ShaderFormat::None;
  Format backbufferFormat_ = Format::BGRA8_Unorm;
  bool vsync_ = true;
  bool inFrame_ = false;
  SDL_GPUCommandBuffer* cmd_ = nullptr;
  SdlGpuCommandList commandList_;

  // Texture uploads since the last flush share one command buffer and copy pass, submitted before the frame's own
  // commands (FlushUploads): one submission per tile was far too slow for pictures streamed in many tiles.
  SDL_GPUCommandBuffer* uploadCmd_ = nullptr;
  SDL_GPUCopyPass* uploadPass_ = nullptr;
  static constexpr Uint32 kUploadStagingSize = 4u << 20;
  SDL_GPUTransferBuffer* uploadStaging_ = nullptr;  // cycled by SDL when a new batch maps it
  Uint32 uploadOffset_ = 0;                         // bytes of it the current batch has used
  void FlushUploads();

  bool captureRequested_ = false;
  bool captureThisFrame_ = false;
  bool captureReady_ = false;
  ImageData captured_;
  SDL_GPUTexture* captureTexture_ = nullptr;
  u32 captureWidth_ = 0;
  u32 captureHeight_ = 0;
};

// ---------------------------------------------------------------------------
// Setup and teardown
// ---------------------------------------------------------------------------
bool SdlGpuDevice::Init(const DeviceDesc& desc) {
  window_ = static_cast<SDL_Window*>(desc.surface.sdlWindow);
  if (!window_) {
    log::Error("The SDL GPU backend needs an SDL window");
    return false;
  }
  offscreen_ = desc.offscreen;
  width_ = desc.width;
  height_ = desc.height;
  vsync_ = desc.vsync;

  SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, desc.enableValidation);
  // The formats our shader build produces (cmake/Shaders.cmake).
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN, true);
  // Nothing here needs the first two, and older cards lack them. Anisotropy is only for looks: tried with it first.
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_CLIP_DISTANCE_BOOLEAN, false);
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_INDIRECT_DRAW_FIRST_INSTANCE_BOOLEAN, false);
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, true);
  SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_D3D12_ALLOW_FEWER_RESOURCE_SLOTS_BOOLEAN, true);
  log::Debug("Startup: opening the graphics card with {}", desc.gpuDriver.empty() ? "whichever of its APIs suits" : desc.gpuDriver);
  if (!desc.gpuDriver.empty()) SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, desc.gpuDriver.c_str());
  device_ = SDL_CreateGPUDeviceWithProperties(props);
  canAnisotropy_ = device_ != nullptr;
  if (!device_) {
    SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_FEATURE_ANISOTROPY_BOOLEAN, false);
    device_ = SDL_CreateGPUDeviceWithProperties(props);
    if (device_) log::Info("The graphics card has no anisotropic filtering");
  }
  SDL_DestroyProperties(props);
  if (!device_) {
    log::Error("Could not create a GPU device{}: {}", desc.gpuDriver.empty() ? "" : " (" + desc.gpuDriver + ")", SDL_GetError());
    return false;
  }
  log::Debug("Startup: giving it the window");
  if (!SDL_ClaimWindowForGPUDevice(device_, window_)) {
    log::Error("SDL_ClaimWindowForGPUDevice failed: {}", SDL_GetError());
    return false;
  }

  driver_ = SDL_GetGPUDeviceDriver(device_);
  const char* name = SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device_), SDL_PROP_GPU_DEVICE_NAME_STRING, nullptr);
  adapter_ = name ? name : driver_;

  const auto about = [&](const char* property) { return SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device_), property, "?"); };
  log::Debug("Graphics driver: {} {} ({})", about(SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING), about(SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING), about(SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING));

  const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device_);
  if (driver_ == "direct3d12" && (formats & SDL_GPU_SHADERFORMAT_DXIL)) shaderFormat_ = ShaderFormat::DXIL;
  else if (formats & SDL_GPU_SHADERFORMAT_SPIRV) shaderFormat_ = ShaderFormat::SPIRV;
  else if (formats & SDL_GPU_SHADERFORMAT_DXIL) shaderFormat_ = ShaderFormat::DXIL;
  else {
    log::Error("GPU driver {} needs a shader format this build does not produce", driver_);
    return false;
  }

  switch (SDL_GetGPUSwapchainTextureFormat(device_, window_)) {
    case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM: backbufferFormat_ = Format::BGRA8_Unorm; break;
    case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM: backbufferFormat_ = Format::RGBA8_Unorm; break;
    default:
      log::Error("Unsupported swapchain format");
      return false;
  }
  ApplyPresentMode();
  log::Info("GPU: SDL_GPU on {} ({}{})", driver_, adapter_, desc.enableValidation ? ", debug mode" : "");
  return true;
}

SdlGpuDevice::~SdlGpuDevice() {
  if (!device_) return;
  FlushUploads();
  SDL_WaitForGPUIdle(device_);
  if (uploadStaging_) SDL_ReleaseGPUTransferBuffer(device_, uploadStaging_);
  const size_t leaked = buffers_.LiveCount() + textures_.LiveCount() + samplers_.LiveCount() + shaders_.LiveCount() +
                        pipelines_.LiveCount();
  if (leaked > 0) log::Warn("RHI: {} resources were still alive at device destruction", leaked);
  pipelines_.ForEachLive([&](PipelineRes& r) { SDL_ReleaseGPUGraphicsPipeline(device_, r.pipeline); });
  shaders_.ForEachLive([&](ShaderRes& r) { SDL_ReleaseGPUShader(device_, r.shader); });
  samplers_.ForEachLive([&](SamplerRes& r) { SDL_ReleaseGPUSampler(device_, r.sampler); });
  textures_.ForEachLive([&](TextureRes& r) { SDL_ReleaseGPUTexture(device_, r.texture); });
  buffers_.ForEachLive([&](BufferRes& r) { SDL_ReleaseGPUBuffer(device_, r.buffer); });
  if (captureTexture_) SDL_ReleaseGPUTexture(device_, captureTexture_);
  if (uploadBuffer_) SDL_ReleaseGPUTransferBuffer(device_, uploadBuffer_);
  if (uploadChunk_) SDL_ReleaseGPUTransferBuffer(device_, uploadChunk_);
  if (offscreenFence_) SDL_ReleaseGPUFence(device_, offscreenFence_);
  if (window_) SDL_ReleaseWindowFromGPUDevice(device_, window_);
  SDL_DestroyGPUDevice(device_);
}

void SdlGpuDevice::ApplyPresentMode() {
  SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;  // always supported
  if (!vsync_) {
    if (SDL_WindowSupportsGPUPresentMode(device_, window_, SDL_GPU_PRESENTMODE_IMMEDIATE)) mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    else if (SDL_WindowSupportsGPUPresentMode(device_, window_, SDL_GPU_PRESENTMODE_MAILBOX)) mode = SDL_GPU_PRESENTMODE_MAILBOX;
  }
  if (!SDL_SetGPUSwapchainParameters(device_, window_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode)) {
    log::Warn("Could not set the present mode: {}", SDL_GetError());
    return;
  }
  log::Debug("Present mode: {}", mode == SDL_GPU_PRESENTMODE_VSYNC       ? "vsync"
                                 : mode == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate"
                                                                         : "mailbox");
}

void SdlGpuDevice::SetVSync(bool enabled) {
  if (enabled == vsync_) return;
  vsync_ = enabled;
  ApplyPresentMode();
}

// ---------------------------------------------------------------------------
// Resources
// ---------------------------------------------------------------------------
BufferHandle SdlGpuDevice::CreateBuffer(const BufferDesc& desc) {
  SSX_ASSERT(desc.size > 0 && desc.size <= 0xFFFFFFFFull);
  SDL_GPUBufferCreateInfo ci{};
  if (HasFlag(desc.usage, BufferUsage::Vertex)) ci.usage |= SDL_GPU_BUFFERUSAGE_VERTEX;
  if (HasFlag(desc.usage, BufferUsage::Index)) ci.usage |= SDL_GPU_BUFFERUSAGE_INDEX;
  if (HasFlag(desc.usage, BufferUsage::Storage)) ci.usage |= SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
  ci.size = static_cast<Uint32>(desc.size);
  BufferRes r;
  r.buffer = SDL_CreateGPUBuffer(device_, &ci);
  r.size = desc.size;
  SSX_ASSERT_MSG(r.buffer != nullptr, "SDL_CreateGPUBuffer: {}", SDL_GetError());
  if (desc.debugName && *desc.debugName) SDL_SetGPUBufferName(device_, r.buffer, desc.debugName);
  return buffers_.Create(r);
}

void SdlGpuDevice::DestroyBuffer(BufferHandle h) {
  BufferRes r;
  if (buffers_.Destroy(h, &r)) SDL_ReleaseGPUBuffer(device_, r.buffer);  // SDL defers until unused
}

bool SdlGpuDevice::SupportsFormat(Format format) const {
  return SDL_GPUTextureSupportsFormat(device_, ToSdl(format), SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
}

TextureHandle SdlGpuDevice::CreateTexture(const TextureDesc& desc) {
  SDL_GPUTextureCreateInfo ci{};
  ci.type = SDL_GPU_TEXTURETYPE_2D;
  ci.format = ToSdl(desc.format);
  ci.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
  if (HasFlag(desc.usage, TextureUsage::ColorTarget)) ci.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
  if (HasFlag(desc.usage, TextureUsage::DepthTarget)) ci.usage |= SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
  ci.width = desc.width;
  ci.height = desc.height;
  ci.layer_count_or_depth = 1;
  ci.num_levels = std::max(desc.mipLevels, 1u);
  TextureRes r{SDL_CreateGPUTexture(device_, &ci), desc.width, desc.height, desc.format, ci.num_levels};
  SSX_ASSERT_MSG(r.texture != nullptr, "SDL_CreateGPUTexture: {}", SDL_GetError());
  if (desc.debugName && *desc.debugName) SDL_SetGPUTextureName(device_, r.texture, desc.debugName);
  return textures_.Create(r);
}

void SdlGpuDevice::DestroyTexture(TextureHandle h) {
  FlushUploads();  // a pending upload may still refer to it
  TextureRes r;
  if (textures_.Destroy(h, &r)) SDL_ReleaseGPUTexture(device_, r.texture);
}

void SdlGpuDevice::UpdateTexture(TextureHandle h, const TextureRegion& region, const void* data, size_t size) {
  const TextureRes* t = textures_.Get(h);
  SSX_ASSERT(t != nullptr);
  SSX_ASSERT(region.level < t->mipLevels && region.x + region.width <= std::max(t->width >> region.level, 1u) && region.y + region.height <= std::max(t->height >> region.level, 1u));
  const size_t bytes = static_cast<size_t>(region.width) * region.height * BytesPerPixel(t->format);
  SSX_ASSERT(size >= bytes);
  if (bytes == 0) return;
  commandList_.stats.uploadedBytes += bytes;

  // Small uploads share the staging buffer, at offsets kept to D3D12's placement alignment (512 bytes); a batch
  // that would overflow it is flushed first, and one too big for it gets a buffer of its own.
  constexpr Uint32 kAlign = 512;
  const Uint32 offset = (uploadOffset_ + kAlign - 1) & ~(kAlign - 1);
  const bool shared = bytes <= kUploadStagingSize;
  if (shared && offset + bytes > kUploadStagingSize) FlushUploads();
  SDL_GPUTransferBuffer* staging = nullptr;
  Uint32 at = 0;
  if (shared) {
    if (!uploadStaging_) {
      SDL_GPUTransferBufferCreateInfo tci{};
      tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
      tci.size = kUploadStagingSize;
      uploadStaging_ = SDL_CreateGPUTransferBuffer(device_, &tci);
    }
    staging = uploadStaging_;
    at = uploadCmd_ ? (uploadOffset_ + kAlign - 1) & ~(kAlign - 1) : 0;
    // A new batch cycles the buffer, so a batch still being read by the GPU keeps its memory.
    u8* mapped = static_cast<u8*>(SDL_MapGPUTransferBuffer(device_, staging, at == 0));
    std::memcpy(mapped + at, data, bytes);
    SDL_UnmapGPUTransferBuffer(device_, staging);
    uploadOffset_ = at + static_cast<Uint32>(bytes);
  } else {
    SDL_GPUTransferBufferCreateInfo tci{};
    tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tci.size = static_cast<Uint32>(bytes);
    staging = SDL_CreateGPUTransferBuffer(device_, &tci);
    void* mapped = SDL_MapGPUTransferBuffer(device_, staging, false);
    std::memcpy(mapped, data, bytes);
    SDL_UnmapGPUTransferBuffer(device_, staging);
  }

  // Recorded into the shared upload command buffer, which is submitted before the frame's commands.
  if (!uploadCmd_) {
    uploadCmd_ = SDL_AcquireGPUCommandBuffer(device_);
    if (!uploadCmd_) {
      log::Error("SDL_AcquireGPUCommandBuffer: {}", SDL_GetError());
      if (!shared) SDL_ReleaseGPUTransferBuffer(device_, staging);
      uploadOffset_ = 0;
      return;
    }
    uploadPass_ = SDL_BeginGPUCopyPass(uploadCmd_);
  }
  SDL_GPUTextureTransferInfo src{};
  src.transfer_buffer = staging;
  src.offset = at;
  src.pixels_per_row = region.width;
  src.rows_per_layer = region.height;
  SDL_GPUTextureRegion dst{};
  dst.texture = t->texture;
  dst.mip_level = region.level;
  dst.x = region.x;
  dst.y = region.y;
  dst.w = region.width;
  dst.h = region.height;
  dst.d = 1;
  SDL_UploadToGPUTexture(uploadPass_, &src, &dst, false);
  if (!shared) SDL_ReleaseGPUTransferBuffer(device_, staging);  // freed once the upload has run
}

// Submits the uploads recorded since the last flush. Submissions run in order, so they land before any later one.
void SdlGpuDevice::FlushUploads() {
  if (!uploadCmd_) return;
  SDL_EndGPUCopyPass(uploadPass_);
  SDL_SubmitGPUCommandBuffer(uploadCmd_);
  uploadPass_ = nullptr;
  uploadCmd_ = nullptr;
  uploadOffset_ = 0;
}

SDL_GPUSampler* SdlGpuDevice::MakeSampler(const SamplerDesc& desc) {
  SDL_GPUSamplerCreateInfo ci{};
  ci.min_filter = ToSdl(desc.minFilter);
  ci.mag_filter = ToSdl(desc.magFilter);
  ci.mipmap_mode = desc.mipmapMode == MipmapMode::Linear ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
  ci.min_lod = 0.0f;
  ci.max_lod = desc.mipmapMode == MipmapMode::None ? 0.0f : 1000.0f;
  ci.address_mode_u = ToSdl(desc.addressModeU);
  ci.address_mode_v = ToSdl(desc.addressModeV);
  ci.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
  if (desc.sharpAtAnAngle && canAnisotropy_ && anisotropy_ > 1 && desc.minFilter == Filter::Linear && desc.magFilter == Filter::Linear) {
    ci.enable_anisotropy = true;
    ci.max_anisotropy = static_cast<float>(anisotropy_);
    // Direct3D 12 only knows this together with blended mipmaps before Windows 11 (AnisoFilterWithPointMipSupported), and
    // drops the whole device over anything else. Where there are to be no mipmaps, max_lod keeps to the first one.
    ci.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    if (SDL_GPUSampler* made = SDL_CreateGPUSampler(device_, &ci)) return made;
    // Only for looks: a card that says it can and then refuses gets the plain kind, as drawing without a sampler crashes.
    log::Warn("No sampler with {}x anisotropic filtering: {}", anisotropy_, SDL_GetError());
    ci.enable_anisotropy = false;
    ci.max_anisotropy = 0.0f;
  }
  return SDL_CreateGPUSampler(device_, &ci);
}

void SdlGpuDevice::SetAnisotropy(u32 samples) {
  samples = std::clamp(samples, 1u, 16u);
  if (std::exchange(anisotropy_, samples) == samples || !canAnisotropy_) return;
  samplers_.ForEachLive([&](SamplerRes& r) {
    if (!r.desc.sharpAtAnAngle) return;
    if (SDL_GPUSampler* made = MakeSampler(r.desc)) SDL_ReleaseGPUSampler(device_, std::exchange(r.sampler, made));  // once the frames that use it are done
  });
}

SamplerHandle SdlGpuDevice::CreateSampler(const SamplerDesc& desc) {
  SamplerRes r{MakeSampler(desc), desc};
  r.desc.debugName = "";
  SSX_ASSERT_MSG(r.sampler != nullptr, "SDL_CreateGPUSampler: {}", SDL_GetError());
  return samplers_.Create(r);
}

void SdlGpuDevice::DestroySampler(SamplerHandle h) {
  SamplerRes r;
  if (samplers_.Destroy(h, &r)) SDL_ReleaseGPUSampler(device_, r.sampler);
}

ShaderHandle SdlGpuDevice::CreateShader(const ShaderDesc& desc) {
  SSX_ASSERT(desc.code != nullptr && desc.codeSize > 0);
  SDL_GPUShaderCreateInfo ci{};
  ci.code_size = desc.codeSize;
  ci.code = static_cast<const Uint8*>(desc.code);
  ci.entrypoint = desc.entryPoint;
  ci.format = shaderFormat_ == ShaderFormat::DXIL ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV;
  ci.stage = desc.stage == ShaderStage::Vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
  ci.num_samplers = desc.numSamplers;
  ci.num_uniform_buffers = desc.numUniformBuffers;
  ci.num_storage_buffers = desc.numStorageBuffers;
  ShaderRes r{SDL_CreateGPUShader(device_, &ci)};
  if (!r.shader) {
    log::Error("Shader '{}' failed to load: {}", desc.debugName ? desc.debugName : "", SDL_GetError());
    return {};
  }
  return shaders_.Create(r);
}

void SdlGpuDevice::DestroyShader(ShaderHandle h) {
  ShaderRes r;
  if (shaders_.Destroy(h, &r)) SDL_ReleaseGPUShader(device_, r.shader);
}

PipelineHandle SdlGpuDevice::CreateGraphicsPipeline(const GraphicsPipelineDesc& desc) {
  const ShaderRes* vs = shaders_.Get(desc.vertexShader);
  const ShaderRes* fs = shaders_.Get(desc.fragmentShader);
  if (!vs || !fs) return {};

  SDL_GPUVertexBufferDescription vb{};
  vb.slot = 0;
  vb.pitch = desc.vertexStride;
  vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
  std::vector<SDL_GPUVertexAttribute> attrs;
  for (const VertexAttribute& a : desc.vertexAttributes) attrs.push_back({a.location, 0, ToSdl(a.format), a.offset});

  SDL_GPUColorTargetDescription target{};
  target.format = ToSdl(desc.colorFormat);
  if (desc.blend == BlendMode::Alpha) {
    target.blend_state.enable_blend = true;
    target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
  } else if (desc.blend == BlendMode::Custom) {
    const BlendState& b = desc.blendState;
    target.blend_state.enable_blend = true;
    target.blend_state.src_color_blendfactor = ToSdl(b.srcColor);
    target.blend_state.dst_color_blendfactor = ToSdl(b.dstColor);
    target.blend_state.color_blend_op = ToSdl(b.colorOp);
    target.blend_state.src_alpha_blendfactor = ToSdl(b.srcAlpha);
    target.blend_state.dst_alpha_blendfactor = ToSdl(b.dstAlpha);
    target.blend_state.alpha_blend_op = ToSdl(b.alphaOp);
  }

  SDL_GPUGraphicsPipelineCreateInfo ci{};
  ci.vertex_shader = vs->shader;
  ci.fragment_shader = fs->shader;
  if (desc.vertexStride > 0) {
    ci.vertex_input_state.vertex_buffer_descriptions = &vb;
    ci.vertex_input_state.num_vertex_buffers = 1;
    ci.vertex_input_state.vertex_attributes = attrs.data();
    ci.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(attrs.size());
  }
  ci.primitive_type = desc.primitive == PrimitiveType::LineList ? SDL_GPU_PRIMITIVETYPE_LINELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
  ci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
  ci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
  ci.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
  ci.target_info.color_target_descriptions = &target;
  ci.target_info.num_color_targets = 1;
  if (desc.depthFormat != Format::Undefined) {
    ci.target_info.has_depth_stencil_target = true;
    ci.target_info.depth_stencil_format = ToSdl(desc.depthFormat);
    ci.depth_stencil_state.enable_depth_test = desc.depth.test;
    ci.depth_stencil_state.enable_depth_write = desc.depth.write;
    ci.depth_stencil_state.compare_op = ToSdl(desc.depth.compare);
  }
  PipelineRes r{SDL_CreateGPUGraphicsPipeline(device_, &ci)};
  if (!r.pipeline) {
    log::Error("Pipeline '{}' failed: {}", desc.debugName ? desc.debugName : "", SDL_GetError());
    return {};
  }
  return pipelines_.Create(r);
}

void SdlGpuDevice::DestroyPipeline(PipelineHandle h) {
  PipelineRes r;
  if (pipelines_.Destroy(h, &r)) SDL_ReleaseGPUGraphicsPipeline(device_, r.pipeline);
}

// ---------------------------------------------------------------------------
// Frames
// ---------------------------------------------------------------------------
SDL_GPUTexture* SdlGpuDevice::EnsureCaptureTexture(u32 width, u32 height) {
  if (captureTexture_ && captureWidth_ == width && captureHeight_ == height) return captureTexture_;
  if (captureTexture_) SDL_ReleaseGPUTexture(device_, captureTexture_);
  SDL_GPUTextureCreateInfo ci{};
  ci.type = SDL_GPU_TEXTURETYPE_2D;
  ci.format = ToSdl(backbufferFormat_);
  // Rendered into, blitted to the window (sampler) and read back.
  ci.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
  ci.width = width;
  ci.height = height;
  ci.layer_count_or_depth = 1;
  ci.num_levels = 1;
  captureTexture_ = SDL_CreateGPUTexture(device_, &ci);
  captureWidth_ = width;
  captureHeight_ = height;
  return captureTexture_;
}

CommandList* SdlGpuDevice::BeginFrame() {
  SSX_ASSERT(!inFrame_);
  FlushUploads();
  cmd_ = SDL_AcquireGPUCommandBuffer(device_);
  if (!cmd_) {
    log::Error("SDL_AcquireGPUCommandBuffer: {}", SDL_GetError());
    return nullptr;
  }
  if (offscreen_) {
    // No swapchain to hold the frames back: wait for the last one instead.
    if (offscreenFence_) {
      SDL_WaitForGPUFences(device_, true, &offscreenFence_, 1);
      SDL_ReleaseGPUFence(device_, offscreenFence_);
      offscreenFence_ = nullptr;
    }
    captureThisFrame_ = captureRequested_;
    renderTarget_ = EnsureCaptureTexture(width_, height_);
    inFrame_ = true;
    commandList_.Begin(cmd_);
    return &commandList_;
  }
  Uint32 w = 0, h = 0;
  swapchainTexture_ = nullptr;
  if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd_, window_, &swapchainTexture_, &w, &h)) {
    log::Error("SDL_WaitAndAcquireGPUSwapchainTexture: {}", SDL_GetError());
    SDL_CancelGPUCommandBuffer(cmd_);
    cmd_ = nullptr;
    return nullptr;
  }
  if (!swapchainTexture_) {  // minimised or otherwise not drawable right now
    SDL_SubmitGPUCommandBuffer(cmd_);
    cmd_ = nullptr;
    return nullptr;
  }
  width_ = w;
  height_ = h;

  // A capture renders into our own texture, which is then copied to the window and read
  // back. Reading the swapchain image directly is not supported on every driver.
  captureThisFrame_ = captureRequested_;
  renderTarget_ = captureThisFrame_ ? EnsureCaptureTexture(w, h) : swapchainTexture_;

  inFrame_ = true;
  uploadChunkUsed_ = kUploadChunk;  // what the last frame wrote is the graphics card's now
  commandList_.Begin(cmd_);
  return &commandList_;
}

void SdlGpuDevice::EndFrame() {
  SSX_ASSERT(inFrame_);
  SSX_ASSERT_MSG(!commandList_.InPass(), "EndFrame with a render pass still open");
  inFrame_ = false;
  stats_ = std::exchange(commandList_.stats, {});
  FlushUploads();  // uploads made during the frame run before its commands, as they did when each was submitted

  if (offscreen_ && !captureThisFrame_) {
    offscreenFence_ = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd_);
    cmd_ = nullptr;
    return;
  }
  if (!captureThisFrame_) {
    SDL_SubmitGPUCommandBuffer(cmd_);
    cmd_ = nullptr;
    return;
  }

  SDL_GPUBlitInfo blit{};
  blit.source.texture = captureTexture_;
  blit.source.w = width_;
  blit.source.h = height_;
  blit.destination.texture = swapchainTexture_;
  blit.destination.w = width_;
  blit.destination.h = height_;
  blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
  blit.filter = SDL_GPU_FILTER_NEAREST;
  if (!offscreen_) SDL_BlitGPUTexture(cmd_, &blit);

  const Uint32 bytes = width_ * height_ * 4;
  SDL_GPUTransferBufferCreateInfo tci{};
  tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
  tci.size = bytes;
  SDL_GPUTransferBuffer* readback = SDL_CreateGPUTransferBuffer(device_, &tci);
  SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd_);
  SDL_GPUTextureRegion src{};
  src.texture = captureTexture_;
  src.w = width_;
  src.h = height_;
  src.d = 1;
  SDL_GPUTextureTransferInfo dst{};
  dst.transfer_buffer = readback;
  SDL_DownloadFromGPUTexture(copy, &src, &dst);
  SDL_EndGPUCopyPass(copy);

  SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd_);
  cmd_ = nullptr;
  SDL_WaitForGPUFences(device_, true, &fence, 1);
  SDL_ReleaseGPUFence(device_, fence);

  const u8* pixels = static_cast<const u8*>(SDL_MapGPUTransferBuffer(device_, readback, false));
  captured_.width = width_;
  captured_.height = height_;
  captured_.rgba.assign(pixels, pixels + bytes);
  SDL_UnmapGPUTransferBuffer(device_, readback);
  SDL_ReleaseGPUTransferBuffer(device_, readback);
  if (backbufferFormat_ == Format::BGRA8_Unorm) {
    for (size_t i = 0; i + 3 < captured_.rgba.size(); i += 4) std::swap(captured_.rgba[i], captured_.rgba[i + 2]);
  }
  captureReady_ = true;
  captureRequested_ = false;
}

// ---------------------------------------------------------------------------
// Command list
// ---------------------------------------------------------------------------
void SdlGpuCommandList::UploadBuffer(BufferHandle buffer, u64 offset, const void* data, size_t size) {
  SSX_ASSERT_MSG(!pass_, "UploadBuffer inside a render pass");
  const BufferRes* b = device_.buffers_.Get(buffer);
  SSX_ASSERT(b != nullptr && offset + size <= b->size);
  if (size == 0) return;
  stats.uploadedBytes += size;

  SDL_GPUTransferBuffer* from = nullptr;
  u32 at = 0;
  if (size <= SdlGpuDevice::kUploadChunk / 4) {
    if (!device_.uploadChunk_) {
      SDL_GPUTransferBufferCreateInfo tci{};
      tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
      tci.size = SdlGpuDevice::kUploadChunk;
      device_.uploadChunk_ = SDL_CreateGPUTransferBuffer(device_.device_, &tci);
    }
    const bool fresh = device_.uploadChunkUsed_ + size > SdlGpuDevice::kUploadChunk;
    if (fresh) device_.uploadChunkUsed_ = 0;
    from = device_.uploadChunk_;
    at = device_.uploadChunkUsed_;
    device_.uploadChunkUsed_ = (at + static_cast<u32>(size) + 15) & ~15u;
    void* mapped = SDL_MapGPUTransferBuffer(device_.device_, from, fresh);
    std::memcpy(static_cast<u8*>(mapped) + at, data, size);
    SDL_UnmapGPUTransferBuffer(device_.device_, from);
  } else {
    if (size > device_.uploadCapacity_) {
      if (device_.uploadBuffer_) SDL_ReleaseGPUTransferBuffer(device_.device_, device_.uploadBuffer_);
      device_.uploadCapacity_ = std::max<u32>(static_cast<u32>(size), std::max<u32>(device_.uploadCapacity_ * 2, 256u << 10));
      SDL_GPUTransferBufferCreateInfo tci{};
      tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
      tci.size = device_.uploadCapacity_;
      device_.uploadBuffer_ = SDL_CreateGPUTransferBuffer(device_.device_, &tci);
    }
    void* mapped = SDL_MapGPUTransferBuffer(device_.device_, device_.uploadBuffer_, true);  // cycle
    std::memcpy(mapped, data, size);
    SDL_UnmapGPUTransferBuffer(device_.device_, device_.uploadBuffer_);
    from = device_.uploadBuffer_;
  }

  SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd_);
  SDL_GPUTransferBufferLocation src{from, at};
  SDL_GPUBufferRegion dst{b->buffer, static_cast<Uint32>(offset), static_cast<Uint32>(size)};
  // Rewriting from offset 0 replaces the contents, so let SDL swap in a fresh buffer
  // rather than wait for frames still reading the old one.
  SDL_UploadToGPUBuffer(copy, &src, &dst, offset == 0);
  SDL_EndGPUCopyPass(copy);
}

void SdlGpuCommandList::GenerateMipmaps(TextureHandle texture) {
  SSX_ASSERT_MSG(!pass_, "GenerateMipmaps inside a render pass");
  const TextureRes* t = device_.textures_.Get(texture);
  SSX_ASSERT(t != nullptr);
  if (t->mipLevels > 1) SDL_GenerateMipmapsForGPUTexture(cmd_, t->texture);
}

void SdlGpuCommandList::BeginRenderingBackbuffer(const ClearColor& clear) {
  RenderPassDesc pass;
  pass.colorLoad = LoadOp::Clear;
  pass.clear = clear;
  BeginRendering(pass);
}

void SdlGpuCommandList::BeginRendering(const RenderPassDesc& pass) {
  SSX_ASSERT_MSG(!pass_, "render pass already open");
  SDL_GPUColorTargetInfo target{};
  u32 width = device_.width_, height = device_.height_;
  if (pass.color) {
    const TextureRes* t = device_.textures_.Get(pass.color);
    SSX_ASSERT(t != nullptr);
    target.texture = t->texture;
    width = t->width;
    height = t->height;
  } else {
    target.texture = device_.renderTarget_;
  }
  target.clear_color = {pass.clear.r, pass.clear.g, pass.clear.b, pass.clear.a};
  target.load_op = ToSdl(pass.colorLoad);
  target.store_op = SDL_GPU_STOREOP_STORE;
  SDL_GPUDepthStencilTargetInfo depth{};
  bool hasDepth = false;
  if (pass.depth) {
    const TextureRes* d = device_.textures_.Get(pass.depth);
    SSX_ASSERT(d != nullptr);
    depth.texture = d->texture;
    depth.clear_depth = pass.clearDepth;
    depth.load_op = ToSdl(pass.depthLoad);
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    hasDepth = true;
  }
  ++stats.passes;
  pass_ = SDL_BeginGPURenderPass(cmd_, &target, 1, hasDepth ? &depth : nullptr);
  SetViewport(0, 0, static_cast<float>(width), static_cast<float>(height));
  SetScissor(0, 0, width, height);
}

void SdlGpuCommandList::EndRendering() {
  SSX_ASSERT_MSG(pass_, "no render pass open");
  SDL_EndGPURenderPass(pass_);
  pass_ = nullptr;
}

void SdlGpuCommandList::SetViewport(float x, float y, float width, float height) {
  const SDL_GPUViewport vp{x, y, width, height, 0.0f, 1.0f};
  SDL_SetGPUViewport(pass_, &vp);
}

void SdlGpuCommandList::SetScissor(i32 x, i32 y, u32 width, u32 height) {
  const SDL_Rect r{x, y, static_cast<int>(width), static_cast<int>(height)};
  SDL_SetGPUScissor(pass_, &r);
}

void SdlGpuCommandList::SetPipeline(PipelineHandle pipeline) {
  const PipelineRes* p = device_.pipelines_.Get(pipeline);
  SSX_ASSERT(p != nullptr && pass_);
  SDL_BindGPUGraphicsPipeline(pass_, p->pipeline);
}

void SdlGpuCommandList::SetBlendConstant(float r, float g, float b, float a) {
  SSX_ASSERT_MSG(pass_, "SetBlendConstant outside a render pass");
  SDL_SetGPUBlendConstants(pass_, SDL_FColor{r, g, b, a});
}

const SDL_GPUTextureSamplerBinding* SdlGpuCommandList::Translate(const TextureSamplerBinding* bindings, u32 count) {
  if (translated_.size() < count) translated_.resize(count);
  for (u32 i = 0; i < count; ++i) {
    const TextureRes* t = device_.textures_.Get(bindings[i].texture);
    const SamplerRes* s = device_.samplers_.Get(bindings[i].sampler);
    SSX_ASSERT(t != nullptr && s != nullptr);
    translated_[i] = {t->texture, s->sampler};
  }
  return translated_.data();
}

void SdlGpuCommandList::SetVertexSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) {
  SDL_BindGPUVertexSamplers(pass_, firstSlot, Translate(bindings, count), count);
}

void SdlGpuCommandList::SetFragmentSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) {
  SDL_BindGPUFragmentSamplers(pass_, firstSlot, Translate(bindings, count), count);
}

void SdlGpuCommandList::SetVertexStorageBuffers(u32 firstSlot, const BufferHandle* buffers, u32 count) {
  SSX_ASSERT_MSG(pass_, "SetVertexStorageBuffers outside a render pass");
  for (u32 i = 0; i < count; ++i) {
    const BufferRes* b = device_.buffers_.Get(buffers[i]);
    SSX_ASSERT(b != nullptr);
    SDL_BindGPUVertexStorageBuffers(pass_, firstSlot + i, &b->buffer, 1);
  }
}

void SdlGpuCommandList::PushVertexUniforms(u32 slot, const void* data, u32 size) {
  SDL_PushGPUVertexUniformData(cmd_, slot, data, size);
}

void SdlGpuCommandList::PushFragmentUniforms(u32 slot, const void* data, u32 size) {
  SDL_PushGPUFragmentUniformData(cmd_, slot, data, size);
}

void SdlGpuCommandList::SetVertexBuffer(BufferHandle buffer, u64 offset) {
  const BufferRes* b = device_.buffers_.Get(buffer);
  SSX_ASSERT(b != nullptr);
  const SDL_GPUBufferBinding binding{b->buffer, static_cast<Uint32>(offset)};
  SDL_BindGPUVertexBuffers(pass_, 0, &binding, 1);
}

void SdlGpuCommandList::SetIndexBuffer(BufferHandle buffer, u64 offset, IndexType type) {
  const BufferRes* b = device_.buffers_.Get(buffer);
  SSX_ASSERT(b != nullptr);
  const SDL_GPUBufferBinding binding{b->buffer, static_cast<Uint32>(offset)};
  SDL_BindGPUIndexBuffer(pass_, &binding, type == IndexType::U16 ? SDL_GPU_INDEXELEMENTSIZE_16BIT : SDL_GPU_INDEXELEMENTSIZE_32BIT);
}

void SdlGpuCommandList::DrawIndexed(u32 indexCount, u32 firstIndex, i32 vertexOffset) {
  SSX_ASSERT_MSG(pass_, "draw outside a render pass");
  ++stats.draws;
  stats.vertices += indexCount;
  SDL_DrawGPUIndexedPrimitives(pass_, indexCount, 1, firstIndex, vertexOffset, 0);
}

void SdlGpuCommandList::Draw(u32 vertexCount, u32 firstVertex) {
  SSX_ASSERT_MSG(pass_, "draw outside a render pass");
  ++stats.draws;
  stats.vertices += vertexCount;
  SDL_DrawGPUPrimitives(pass_, vertexCount, 1, firstVertex, 0);
}

}  // namespace

std::unique_ptr<Device> CreateSdlGpuDevice(const DeviceDesc& desc) {
  auto device = std::make_unique<SdlGpuDevice>();
  if (!device->Init(desc)) return nullptr;
  return device;
}

std::vector<std::string> AvailableGpuDrivers() {
  std::vector<std::string> out;
  const int n = SDL_GetNumGPUDrivers();
  for (int i = 0; i < n; ++i) {
    if (const char* name = SDL_GetGPUDriver(i)) out.emplace_back(name);
  }
  return out;
}

}  // namespace ssx::rhi
