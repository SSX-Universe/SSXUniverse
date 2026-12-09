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

  // Starts a pass that targets the backbuffer, clearing it.
  virtual void BeginRenderingBackbuffer(const ClearColor& clear) = 0;
  virtual void EndRendering() = 0;

  virtual void SetViewport(float x, float y, float width, float height) = 0;
  virtual void SetScissor(i32 x, i32 y, u32 width, u32 height) = 0;

  virtual void SetPipeline(PipelineHandle pipeline) = 0;
  // Binds texture+sampler pairs to consecutive slots starting at `firstSlot`.
  virtual void SetVertexSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) = 0;
  virtual void SetFragmentSamplers(u32 firstSlot, const TextureSamplerBinding* bindings, u32 count) = 0;
  // Sets uniform block `slot` for the following draws. `size` should be a multiple of 16.
  virtual void PushVertexUniforms(u32 slot, const void* data, u32 size) = 0;
  virtual void PushFragmentUniforms(u32 slot, const void* data, u32 size) = 0;

  virtual void SetVertexBuffer(BufferHandle buffer, u64 offset) = 0;
  virtual void SetIndexBuffer(BufferHandle buffer, u64 offset, IndexType type) = 0;
  virtual void DrawIndexed(u32 indexCount, u32 firstIndex, i32 vertexOffset) = 0;
};

}  // namespace ssx::rhi
