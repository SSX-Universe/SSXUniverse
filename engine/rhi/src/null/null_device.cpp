// Null backend: accepts every call, draws nothing. Lets tests and CI exercise
// everything above the RHI without a GPU or a window. It still checks the rules a real
// backend would enforce (uploads outside render passes), so tests catch misuse.
#include "ssx/core/assert.h"
#include "ssx/rhi/device.h"
#include "ssx/rhi/handle_pool.h"

namespace ssx::rhi {
namespace {

struct NullBuffer {
  u64 size = 0;
};
struct NullTexture {
  u32 width = 0;
  u32 height = 0;
};
struct Dummy {
  int unused = 0;
};

class NullDevice;

class NullCommandList final : public CommandList {
public:
  explicit NullCommandList(NullDevice& device) : device_(device) {}
  void UploadBuffer(BufferHandle buffer, u64 offset, const void* data, size_t size) override;
  void BeginRenderingBackbuffer(const ClearColor&) override {
    SSX_ASSERT_MSG(!inPass_, "render pass already open");
    inPass_ = true;
  }
  void EndRendering() override {
    SSX_ASSERT_MSG(inPass_, "no render pass open");
    inPass_ = false;
  }
  void SetViewport(float, float, float, float) override {}
  void SetScissor(i32, i32, u32, u32) override {}
  void SetPipeline(PipelineHandle) override {}
  void SetVertexSamplers(u32, const TextureSamplerBinding*, u32) override {}
  void SetFragmentSamplers(u32, const TextureSamplerBinding*, u32) override {}
  void PushVertexUniforms(u32, const void*, u32) override {}
  void PushFragmentUniforms(u32, const void*, u32) override {}
  void SetVertexBuffer(BufferHandle, u64) override {}
  void SetIndexBuffer(BufferHandle, u64, IndexType) override {}
  void DrawIndexed(u32, u32, i32) override {
    SSX_ASSERT_MSG(inPass_, "draw outside a render pass");
  }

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

  BufferHandle CreateBuffer(const BufferDesc& desc) override { return buffers_.Create(NullBuffer{desc.size}); }
  void DestroyBuffer(BufferHandle h) override { buffers_.Destroy(h); }

  TextureHandle CreateTexture(const TextureDesc& desc) override { return textures_.Create(NullTexture{desc.width, desc.height}); }
  void DestroyTexture(TextureHandle h) override { textures_.Destroy(h); }
  void UpdateTexture(TextureHandle h, const TextureRegion& r, const void*, size_t) override {
    const NullTexture* t = textures_.Get(h);
    SSX_ASSERT(t != nullptr);
    SSX_ASSERT(r.x + r.width <= t->width && r.y + r.height <= t->height);
  }

  SamplerHandle CreateSampler(const SamplerDesc&) override { return samplers_.Create(Dummy{}); }
  void DestroySampler(SamplerHandle h) override { samplers_.Destroy(h); }
  ShaderHandle CreateShader(const ShaderDesc&) override { return shaders_.Create(Dummy{}); }
  void DestroyShader(ShaderHandle h) override { shaders_.Destroy(h); }
  PipelineHandle CreateGraphicsPipeline(const GraphicsPipelineDesc&) override { return pipelines_.Create(Dummy{}); }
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
  void EndFrame() override {}

  void CaptureNextFrame() override {}
  bool TakeCapturedFrame(ImageData&) override { return false; }  // nothing is ever rendered

  const NullBuffer* Buffer(BufferHandle h) { return buffers_.Get(h); }

private:
  u32 width_;
  u32 height_;
  bool vsync_ = true;
  NullCommandList cmd_;
  HandlePool<NullBuffer, BufferHandle> buffers_;
  HandlePool<NullTexture, TextureHandle> textures_;
  HandlePool<Dummy, SamplerHandle> samplers_;
  HandlePool<Dummy, ShaderHandle> shaders_;
  HandlePool<Dummy, PipelineHandle> pipelines_;
};

void NullCommandList::UploadBuffer(BufferHandle buffer, u64 offset, const void*, size_t size) {
  SSX_ASSERT_MSG(!inPass_, "UploadBuffer inside a render pass");
  const NullBuffer* b = device_.Buffer(buffer);
  SSX_ASSERT(b != nullptr);
  SSX_ASSERT(offset + size <= b->size);
}

}  // namespace

std::unique_ptr<Device> CreateNullDevice(const DeviceDesc& desc) { return std::make_unique<NullDevice>(desc); }

}  // namespace ssx::rhi
