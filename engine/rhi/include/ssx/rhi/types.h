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

// D32_Float is a depth format: a texture of it can be a depth target and be sampled (its red channel).
// BC7_Unorm is packed in blocks of 4x4 pixels: only sampled, filled level by level with whole blocks, and not on every device
// (Device::SupportsFormat). CPU rasteriser: unpack it as it is uploaded (ssx/core/packed_image.h).
enum class Format : u8 { Undefined, R8_Unorm, RGBA8_Unorm, BGRA8_Unorm, D32_Float, BC7_Unorm };
enum class VertexFormat : u8 { Float2, Float3, Float4, UByte4_Unorm };
enum class IndexType : u8 { U16, U32 };

// Storage: read by vertex shaders by address (CommandList::SetVertexStorageBuffers).
enum class BufferUsage : u32 { None = 0, Vertex = 1, Index = 2, Storage = 4 };
SSX_ENUM_FLAGS(BufferUsage)

// What a texture can be used for. Every texture can be sampled; ColorTarget and DepthTarget make it a render pass
// target (and a mipmapped texture needs ColorTarget for GenerateMipmaps).
enum class TextureUsage : u32 { Sampled = 1, ColorTarget = 2, DepthTarget = 4 };
SSX_ENUM_FLAGS(TextureUsage)

enum class Filter : u8 { Nearest, Linear };
enum class AddressMode : u8 { ClampToEdge, Repeat };
// None samples the top level only, whatever the texture has.
enum class MipmapMode : u8 { None, Nearest, Linear };

// Opaque and Alpha are the common cases; Custom uses GraphicsPipelineDesc::blendState.
enum class BlendMode : u8 { Opaque, Alpha, Custom };
// CPU rasteriser: each is a per-channel product or sum, done per pixel after the fragment.
enum class BlendFactor : u8 {
  Zero,
  One,
  SrcColor,
  OneMinusSrcColor,
  DstColor,
  OneMinusDstColor,
  SrcAlpha,
  OneMinusSrcAlpha,
  DstAlpha,
  OneMinusDstAlpha,
  Constant,          // CommandList::SetBlendConstant
  OneMinusConstant,
};
enum class BlendOp : u8 { Add, Subtract, ReverseSubtract, Min, Max };
enum class CompareOp : u8 { Never, Less, Equal, LessOrEqual, Greater, NotEqual, GreaterOrEqual, Always };
enum class PrimitiveType : u8 { TriangleList, LineList };
// What a render pass does with a target's old contents.
enum class LoadOp : u8 { Load, Clear, DontCare };

// --- Descriptions ----------------------------------------------------------
// GPU-side buffer. Fill it with CommandList::UploadBuffer before a render pass.
struct BufferDesc {
  u64 size = 0;
  BufferUsage usage = BufferUsage::None;
  const char* debugName = "";
};

// 2D texture. Fill it with Device::UpdateTexture (the top level) and, when it has more levels,
// CommandList::GenerateMipmaps; or draw into it (TextureUsage::ColorTarget, DepthTarget).
struct TextureDesc {
  u32 width = 0;
  u32 height = 0;
  Format format = Format::RGBA8_Unorm;
  TextureUsage usage = TextureUsage::Sampled;
  u32 mipLevels = 1;
  const char* debugName = "";
};

struct TextureRegion {
  u32 x = 0;
  u32 y = 0;
  u32 width = 0;
  u32 height = 0;
  u32 level = 0;  // in whose own pixels the rest is
};

struct SamplerDesc {
  Filter minFilter = Filter::Linear;
  Filter magFilter = Filter::Linear;
  MipmapMode mipmapMode = MipmapMode::None;
  AddressMode addressModeU = AddressMode::ClampToEdge;
  AddressMode addressModeV = AddressMode::ClampToEdge;
  bool sharpAtAnAngle = false;  // for surfaces of a world: follows Device::SetAnisotropy. Both filters have to be linear
  const char* debugName = "";
};

// Shader resources are bound by slot, per stage:
//   samplers         a texture and its sampler together, slots 0..numSamplers-1
//   storage buffers  read-only data of any size a shader reads by address (HLSL ByteAddressBuffer), slots
//                    0..numStorageBuffers-1; their registers follow the samplers'. Vertex shaders only so far
//   uniform buffers  small blocks pushed per draw, slots 0..numUniformBuffers-1
// HLSL sources must use SDL_GPU's register layout (see engine/render/shaders/ui.hlsl).
struct ShaderDesc {
  ShaderStage stage = ShaderStage::Vertex;
  const void* code = nullptr;
  size_t codeSize = 0;
  const char* entryPoint = "main";
  u32 numSamplers = 0;
  u32 numUniformBuffers = 0;
  u32 numStorageBuffers = 0;
  const char* debugName = "";
};

struct VertexAttribute {
  u32 location = 0;
  VertexFormat format = VertexFormat::Float2;
  u32 offset = 0;
};

// result = (src * srcFactor) op (dst * dstFactor), colour and alpha separately.
struct BlendState {
  BlendOp colorOp = BlendOp::Add;
  BlendFactor srcColor = BlendFactor::One;
  BlendFactor dstColor = BlendFactor::Zero;
  BlendOp alphaOp = BlendOp::Add;
  BlendFactor srcAlpha = BlendFactor::One;
  BlendFactor dstAlpha = BlendFactor::Zero;
  friend bool operator==(const BlendState&, const BlendState&) = default;
};

// Depth 0 is near and 1 far. Needs a depth target in the pass (depthFormat below).
struct DepthState {
  bool test = false;
  bool write = false;  // only with test on, as on every GPU: to write whatever is there, compare Always
  CompareOp compare = CompareOp::LessOrEqual;
  friend bool operator==(const DepthState&, const DepthState&) = default;
};

struct GraphicsPipelineDesc {
  ShaderHandle vertexShader;
  ShaderHandle fragmentShader;
  u32 vertexStride = 0;  // 0: no vertex buffer (the vertex shader makes its positions)
  std::vector<VertexAttribute> vertexAttributes;
  PrimitiveType primitive = PrimitiveType::TriangleList;
  BlendMode blend = BlendMode::Opaque;
  BlendState blendState;  // when blend is Custom
  DepthState depth;
  Format colorFormat = Format::BGRA8_Unorm;
  Format depthFormat = Format::Undefined;  // the pass's depth target, or Undefined for none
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

// A render pass into textures. An invalid color handle means the backbuffer.
struct RenderPassDesc {
  TextureHandle color;
  LoadOp colorLoad = LoadOp::Load;
  ClearColor clear;
  TextureHandle depth;  // optional, a D32_Float DepthTarget of the colour target's size
  LoadOp depthLoad = LoadOp::Load;
  float clearDepth = 1.0f;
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
  // Draw into a texture of the device's own and never show it, for test runs whose window stays hidden. (SDL_GPU: no
  // swapchain image is acquired, which Vulkan refuses for a hidden window; a CPU rasteriser would just skip the copy.)
  bool offscreen = false;
  // SdlGpu only: "vulkan", "direct3d12", "metal", or empty to let SDL choose.
  std::string gpuDriver;
  const char* appName = "SSX Universe";
};

// GPU drivers the SdlGpu backend was built with, in SDL's order of preference
// (for example "vulkan", "direct3d12"). Does not check that the machine supports them.
std::vector<std::string> AvailableGpuDrivers();

}  // namespace ssx::rhi
