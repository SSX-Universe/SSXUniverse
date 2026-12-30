// Null backend: accepts every call, draws nothing. Lets tests and CI exercise
// everything above the RHI without a GPU or a window. It still checks the rules a real
// backend would enforce (uploads outside render passes), so tests catch misuse.
#include "ssx/core/assert.h"
#include "ssx/rhi/device.h"
#include "ssx/rhi/handle_pool.h"

#include <algorithm>
#include <utility>

namespace ssx::rhi {
namespace {

struct NullBuffer {
  u64 size = 0;
  BufferUsage usage = BufferUsage::None;
};
struct NullTexture {
  u32 width = 0;
  u32 height = 0;
  TextureUsage usage = TextureUsage::Sampled;
  u32 mipLevels = 1;
};
struct Dummy {
  int unused = 0;
};

class NullDevice;

class NullCommandList final : public CommandList {
public:
  explicit NullCommandList(NullDevice& device) : device_(device) {}
  void UploadBuffer(BufferHandle buffer, u64 offset, const void* data, size_t size) override;
  void GenerateMipmaps(TextureHandle texture) override;
  void BeginRenderingBackbuffer(const ClearColor&) override {
    SSX_ASSERT_MSG(!inPass_, "render pass already open");
    ++stats.passes;
    inPass_ = true;
  }
  void BeginRendering(const RenderPassDesc& pass) override;
  void EndRendering() override {
    SSX_ASSERT_MSG(inPass_, "no render pass open");
    inPass_ = false;
  }
  void SetViewport(float, float, float, float) override {}
  void SetScissor(i32, i32, u32, u32) override {}
  void SetPipeline(PipelineHandle) override {}
  void SetBlendConstant(float, float, float, float) override {
    SSX_ASSERT_MSG(inPass_, "SetBlendConstant outside a render pass");
  }
  void SetVertexSamplers(u32, const TextureSamplerBinding*, u32) override {}
  void SetFragmentSamplers(u32, const TextureSamplerBinding*, u32) override {}
  void SetVertexStorageBuffers(u32, const BufferHandle* buffers, u32 count) override;
  void PushVertexUniforms(u32, const void*, u32) override {}
  void PushFragmentUniforms(u32, const void*, u32) override {}
  void SetVertexBuffer(BufferHandle, u64) override {}
  void SetIndexBuffer(BufferHandle, u64, IndexType) override {}
  void DrawIndexed(u32 indexCount, u32, i32) override {
    SSX_ASSERT_MSG(inPass_, "draw outside a render pass");
    ++stats.draws;
    stats.vertices += indexCount;
  }
  void Draw(u32 vertexCount, u32) override {
    SSX_ASSERT_MSG(inPass_, "draw outside a render pass");
    ++stats.draws;
    stats.vertices += vertexCount;
  }

  FrameStats stats;  // of the frame being recorded

private:
  NullDevice& device_;
  bool inPass_ = false;
};

class NullDevice final : public Device {
public:
  explicit NullDevice(const DeviceDesc& desc)
      : width_(desc.width ? desc.width : 1280), height_(desc.height ? desc.height : 720), cmd_(*this) {}

  Backend GetBackend() const override { return Backend::Null; }
  const char* GetDriverName() const override { return "null"; }
  const char* GetAdapterName() const override { return "Null device"; }
  ShaderFormat GetShaderFormat() const override { return ShaderFormat::None; }

  BufferHandle CreateBuffer(const BufferDesc& desc) override { return buffers_.Create(NullBuffer{desc.size, desc.usage}); }
  void DestroyBuffer(BufferHandle h) override { buffers_.Destroy(h); }

  bool SupportsFormat(Format format) const override { return format != Format::Undefined; }
  TextureHandle CreateTexture(const TextureDesc& desc) override {
    SSX_ASSERT(desc.mipLevels <= 1 || desc.format == Format::BC7_Unorm || HasFlag(desc.usage, TextureUsage::ColorTarget));
    SSX_ASSERT((desc.format == Format::D32_Float) == HasFlag(desc.usage, TextureUsage::DepthTarget));
    return textures_.Create(NullTexture{desc.width, desc.height, desc.usage, std::max(desc.mipLevels, 1u)});
  }
  void DestroyTexture(TextureHandle h) override { textures_.Destroy(h); }
  void UpdateTexture(TextureHandle h, const TextureRegion& r, const void*, size_t size) override {
    const NullTexture* t = textures_.Get(h);
    SSX_ASSERT(t != nullptr);
    SSX_ASSERT(r.level < t->mipLevels && r.x + r.width <= std::max(t->width >> r.level, 1u) && r.y + r.height <= std::max(t->height >> r.level, 1u));
    cmd_.stats.uploadedBytes += size;
  }

  SamplerHandle CreateSampler(const SamplerDesc&) override { return samplers_.Create(Dummy{}); }
  void DestroySampler(SamplerHandle h) override { samplers_.Destroy(h); }
  void SetAnisotropy(u32 samples) override { SSX_ASSERT_MSG(samples >= 1 && samples <= 16, "SetAnisotropy: {}", samples); }
  ShaderHandle CreateShader(const ShaderDesc&) override { return shaders_.Create(Dummy{}); }
  void DestroyShader(ShaderHandle h) override { shaders_.Destroy(h); }
  PipelineHandle CreateGraphicsPipeline(const GraphicsPipelineDesc& desc) override {
    SSX_ASSERT_MSG(desc.depth.test || !desc.depth.write, "depth writes need the depth test on (compare Always)");
    return pipelines_.Create(Dummy{});
  }
  void DestroyPipeline(PipelineHandle h) override { pipelines_.Destroy(h); }

  Format GetBackbufferFormat() const override { return Format::BGRA8_Unorm; }
  void GetBackbufferSize(u32& w, u32& h) const override {
    w = width_;
    h = height_;
  }
  void Resize(u32 w, u32 h) override {
    width_ = w;
    height_ = h;
  }
  void SetVSync(bool enabled) override { vsync_ = enabled; }
  bool GetVSync() const override { return vsync_; }

  CommandList* BeginFrame() override {
    if (width_ == 0 || height_ == 0) return nullptr;
    return &cmd_;
  }
  void EndFrame() override { stats_ = std::exchange(cmd_.stats, {}); }
  const FrameStats& GetFrameStats() const override { return stats_; }

  void CaptureNextFrame() override {}
  bool TakeCapturedFrame(ImageData&) override { return false; }  // nothing is ever rendered

  const NullBuffer* Buffer(BufferHandle h) { return buffers_.Get(h); }
  const NullTexture* Texture(TextureHandle h) { return textures_.Get(h); }

private:
  u32 width_;
  u32 height_;
  bool vsync_ = true;
  FrameStats stats_;
  NullCommandList cmd_;
  HandlePool<NullBuffer, BufferHandle> buffers_;
  HandlePool<NullTexture, TextureHandle> textures_;
  HandlePool<Dummy, SamplerHandle> samplers_;
  HandlePool<Dummy, ShaderHandle> shaders_;
  HandlePool<Dummy, PipelineHandle> pipelines_;
};

void NullCommandList::GenerateMipmaps(TextureHandle texture) {
  SSX_ASSERT_MSG(!inPass_, "GenerateMipmaps inside a render pass");
  const NullTexture* t = device_.Texture(texture);
  SSX_ASSERT(t != nullptr);
  SSX_ASSERT_MSG(t->mipLevels <= 1 || HasFlag(t->usage, TextureUsage::ColorTarget), "mipmapped textures need ColorTarget");
}

void NullCommandList::BeginRendering(const RenderPassDesc& pass) {
  ++stats.passes;
  SSX_ASSERT_MSG(!inPass_, "render pass already open");
  if (pass.color) {
    const NullTexture* c = device_.Texture(pass.color);
    SSX_ASSERT_MSG(c != nullptr && HasFlag(c->usage, TextureUsage::ColorTarget), "colour target is not a ColorTarget texture");
    if (pass.depth) {
      const NullTexture* d = device_.Texture(pass.depth);
      SSX_ASSERT_MSG(d != nullptr && HasFlag(d->usage, TextureUsage::DepthTarget), "depth target is not a DepthTarget texture");
      SSX_ASSERT_MSG(d->width == c->width && d->height == c->height, "depth and colour targets differ in size");
    }
  }
  inPass_ = true;
}

void NullCommandList::SetVertexStorageBuffers(u32, const BufferHandle* buffers, u32 count) {
  SSX_ASSERT_MSG(inPass_, "SetVertexStorageBuffers outside a render pass");
  for (u32 i = 0; i < count; ++i) {
    const NullBuffer* b = device_.Buffer(buffers[i]);
    SSX_ASSERT_MSG(b != nullptr && HasFlag(b->usage, BufferUsage::Storage), "not a Storage buffer");
  }
}

void NullCommandList::UploadBuffer(BufferHandle buffer, u64 offset, const void*, size_t size) {
  SSX_ASSERT_MSG(!inPass_, "UploadBuffer inside a render pass");
  const NullBuffer* b = device_.Buffer(buffer);
  SSX_ASSERT(b != nullptr);
  SSX_ASSERT(offset + size <= b->size);
  stats.uploadedBytes += size;
}

}  // namespace

std::unique_ptr<Device> CreateNullDevice(const DeviceDesc& desc) { return std::make_unique<NullDevice>(desc); }

}  // namespace ssx::rhi
