#pragma once

#include "ssx/rhi/device.h"

#include <span>

namespace ssx::rhi {

// One stage of a shader that is built into the program, in every bytecode a device may want.
struct EmbeddedShader {
  const char* name;
  ShaderStage stage;
  std::span<const unsigned char> spirv;
  std::span<const unsigned char> dxil;
};

// Makes the shader from the bytecode this device takes. False, with the reason logged, if it can't.
bool CreateEmbeddedShader(Device& device, const EmbeddedShader& shader, u32 numSamplers, u32 numUniformBuffers, ShaderHandle& out,
                          u32 numStorageBuffers = 0);

}  // namespace ssx::rhi

// Declares a shader added with ssx_add_shaders(<library> NAME name ...): use at global scope, then
// SSX_SHADER_VERTEX(name) and SSX_SHADER_FRAGMENT(name) give its stages.
#define SSX_DECLARE_SHADER(name)                                                        \
  extern const unsigned char kShader_##name##_vert_spv[], kShader_##name##_vert_dxil[]; \
  extern const unsigned char kShader_##name##_frag_spv[], kShader_##name##_frag_dxil[]; \
  extern const unsigned kShader_##name##_vert_spvSize, kShader_##name##_vert_dxilSize;  \
  extern const unsigned kShader_##name##_frag_spvSize, kShader_##name##_frag_dxilSize;

#define SSX_SHADER_STAGE_(name, suffix, stage)                                                             \
  ::ssx::rhi::EmbeddedShader {                                                                             \
    #name, ::ssx::rhi::ShaderStage::stage, {kShader_##name##_##suffix##_spv, kShader_##name##_##suffix##_spvSize}, \
        {kShader_##name##_##suffix##_dxil, kShader_##name##_##suffix##_dxilSize}                           \
  }
#define SSX_SHADER_VERTEX(name) SSX_SHADER_STAGE_(name, vert, Vertex)
#define SSX_SHADER_FRAGMENT(name) SSX_SHADER_STAGE_(name, frag, Fragment)
