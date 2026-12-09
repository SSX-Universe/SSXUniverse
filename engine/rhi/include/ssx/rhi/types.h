#pragma once

#include "ssx/core/enum_flags.h"
#include "ssx/core/types.h"
#include "ssx/platform/surface.h"

#include <string>
#include <string_view>
#include <vector>

// Public RHI types. Nothing here may mention a graphics API. The shape follows SDL_GPU
// (docs/adr/0002-sdl-gpu-backend.md) so that backend is a thin translation, while staying
// simple enough for a CPU rasteriser to implement.
namespace ssx::rhi {

// --- Handles ---------------------------------------------------------------
// Opaque, generation-checked. A default-constructed handle is invalid.
template <class Tag>
struct Handle {
  u32 index = 0;
  u32 generation = 0;

  constexpr bool IsValid() const { return generation != 0; }
  constexpr explicit operator bool() const { return IsValid(); }
  friend constexpr bool operator==(Handle, Handle) = default;
};

using BufferHandle = Handle<struct BufferTag>;
using TextureHandle = Handle<struct TextureTag>;
using SamplerHandle = Handle<struct SamplerTag>;
using ShaderHandle = Handle<struct ShaderTag>;
using PipelineHandle = Handle<struct PipelineTag>;

// --- Enums -----------------------------------------------------------------
enum class Backend : u8 {
  Null,      // draws nothing; tests and CI
  SdlGpu,    // SDL_GPU: Vulkan, Direct3D 12, Metal
  Software,  // CPU rasteriser (not built yet)
};

const char* BackendName(Backend backend);
bool ParseBackend(std::string_view text, Backend& out);

// The bytecode a device consumes. None means the backend ignores shader code.
enum class ShaderFormat : u8 { None, SPIRV, DXIL, MSL };
enum class ShaderStage : u8 { Vertex, Fragment };

enum class Format : u8 { Undefined, R8_Unorm, RGBA8_Unorm, BGRA8_Unorm };
enum class VertexFormat : u8 { Float2, Float3, Float4, UByte4_Unorm };
enum class IndexType : u8 { U16, U32 };

enum class BufferUsage : u32 { None = 0, Vertex = 1, Index = 2 };
SSX_ENUM_FLAGS(BufferUsage)

enum class Filter : u8 { Nearest, Linear };
enum class AddressMode : u8 { ClampToEdge, Repeat };
enum class BlendMode : u8 { Opaque, Alpha };

// --- Descriptions ----------------------------------------------------------
// GPU-side buffer. Fill it with CommandList::UploadBuffer before a render pass.
struct BufferDesc {
  u64 size = 0;
  BufferUsage usage = BufferUsage::None;
  const char* debugName = "";
};

// Sampled 2D texture with one mip level. Fill it with Device::UpdateTexture.
struct TextureDesc {
  u32 width = 0;
  u32 height = 0;
  Format format = Format::RGBA8_Unorm;
  const char* debugName = "";
};

struct TextureRegion {
  u32 x = 0;
  u32 y = 0;
  u32 width = 0;
  u32 height = 0;
};

struct SamplerDesc {
  Filter minFilter = Filter::Linear;
  Filter magFilter = Filter::Linear;
  AddressMode addressMode = AddressMode::ClampToEdge;
  const char* debugName = "";
};

// Shader resources are bound by slot, per stage:
//   samplers         a texture and its sampler together, slots 0..numSamplers-1
//   uniform buffers  small blocks pushed per draw, slots 0..numUniformBuffers-1
// HLSL sources must use SDL_GPU's register layout (see engine/render/shaders/ui.hlsl).
struct ShaderDesc {
  ShaderStage stage = ShaderStage::Vertex;
  const void* code = nullptr;
  size_t codeSize = 0;
  const char* entryPoint = "main";
  u32 numSamplers = 0;
  u32 numUniformBuffers = 0;
  const char* debugName = "";
};

struct VertexAttribute {
  u32 location = 0;
  VertexFormat format = VertexFormat::Float2;
  u32 offset = 0;
};

struct GraphicsPipelineDesc {
  ShaderHandle vertexShader;
  ShaderHandle fragmentShader;
  u32 vertexStride = 0;
  std::vector<VertexAttribute> vertexAttributes;
  BlendMode blend = BlendMode::Opaque;
  Format colorFormat = Format::BGRA8_Unorm;
  const char* debugName = "";
};

struct TextureSamplerBinding {
  TextureHandle texture;
  SamplerHandle sampler;
};

struct ClearColor {
  float r = 0.0f;
  float g = 0.0f;
  float b = 0.0f;
  float a = 1.0f;
};

struct ImageData {
  u32 width = 0;
  u32 height = 0;
  std::vector<u8> rgba;  // tightly packed, 4 bytes per pixel
};

struct DeviceDesc {
  Backend backend = Backend::Null;
  platform::SurfaceInfo surface;
  u32 width = 0;   // initial backbuffer size in pixels
  u32 height = 0;
  bool enableValidation = false;
  bool vsync = true;
  // SdlGpu only: "vulkan", "direct3d12", "metal", or empty to let SDL choose.
  std::string gpuDriver;
  const char* appName = "SSX Universe";
};

// GPU drivers the SdlGpu backend was built with, in SDL's order of preference
// (for example "vulkan", "direct3d12"). Does not check that the machine supports them.
std::vector<std::string> AvailableGpuDrivers();

}  // namespace ssx::rhi
