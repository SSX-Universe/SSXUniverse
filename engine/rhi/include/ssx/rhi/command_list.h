#pragma once

#include "ssx/rhi/types.h"

namespace ssx::rhi {

// Records GPU work for one frame. Obtained from Device::BeginFrame and valid until
// Device::EndFrame. A frame is: uploads, then one or more render passes.
class CommandList {
public:
  virtual ~CommandList() = default;

  // Copies data into a buffer. Only outside a render pass (before BeginRenderingBackbuffer).
  // Rewriting a buffer from offset 0 every frame is the expected pattern and never stalls.
  virtual void UploadBuffer(BufferHandle buffer, u64 offset, const void* data, size_t size) = 0;

  // Makes the levels below the top of a mipmapped texture from its top level. Only outside a
  // render pass; the texture needs TextureUsage::ColorTarget.
  virtual void GenerateMipmaps(TextureHandle texture) = 0;

  // Starts a pass that targets the backbuffer, clearing it.
  virtual void BeginRenderingBackbuffer(const ClearColor& clear) = 0;
  // Starts a pass into textures (or the backbuffer: see RenderPassDesc). The viewport and scissor start as the
  // whole target. A texture drawn into here may not be sampled in the same pass.
  virtual void BeginRendering(const RenderPassDesc& pass) = 0;
  virtual void EndRendering() = 0;

  virtual void SetViewport(float x, float y, float width, float height) = 0;
  virtual void SetScissor(i32 x, i32 y, u32 width, u32 height) = 0;

  virtual void SetPipeline(PipelineHandle pipeline) = 0;
  // The colour BlendFactor::Constant stands for, for the following draws.
  virtual void SetBlendConstant(float r, float g, float b, float a) = 0;
  // Binds texture+sampler pairs to consecutive slots starting at `firstSlot`.
  virtual void SetVertexSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) = 0;
  virtual void SetFragmentSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) = 0;
  // Binds BufferUsage::Storage buffers to consecutive slots of the vertex shader. SDL_GPU: vertex storage buffers;
  // a CPU rasteriser: plain arrays its vertex function reads.
  virtual void SetVertexStorageBuffers(u32 firstSlot, const BufferHandle* buffers, u32 count) = 0;
  // Sets uniform block `slot` for the following draws. `size` should be a multiple of 16.
  virtual void PushVertexUniforms(u32 slot, const void* data, u32 size) = 0;
  virtual void PushFragmentUniforms(u32 slot, const void* data, u32 size) = 0;

  virtual void SetVertexBuffer(BufferHandle buffer, u64 offset) = 0;
  virtual void SetIndexBuffer(BufferHandle buffer, u64 offset, IndexType type) = 0;
  virtual void DrawIndexed(u32 indexCount, u32 firstIndex, i32 vertexOffset) = 0;
  // Draws without an index buffer (vertices firstVertex .. firstVertex + vertexCount - 1).
  virtual void Draw(u32 vertexCount, u32 firstVertex) = 0;
};

}  // namespace ssx::rhi
