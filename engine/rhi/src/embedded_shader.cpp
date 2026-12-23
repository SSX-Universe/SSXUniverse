#include "ssx/rhi/embedded_shader.h"

#include "ssx/core/log.h"

namespace ssx::rhi {

bool CreateEmbeddedShader(Device& device, const EmbeddedShader& shader, u32 numSamplers, u32 numUniformBuffers, ShaderHandle& out,
                          u32 numStorageBuffers) {
  static const u32 kDummy = 0;  // the null backend ignores shader code
  ShaderDesc desc;
  desc.stage = shader.stage;
  desc.entryPoint = shader.stage == ShaderStage::Vertex ? "VSMain" : "PSMain";  // entry points in the HLSL source
  desc.numSamplers = numSamplers;
  desc.numUniformBuffers = numUniformBuffers;
  desc.numStorageBuffers = numStorageBuffers;
  desc.debugName = shader.name;
  desc.code = &kDummy;
  desc.codeSize = sizeof(kDummy);
  switch (device.GetShaderFormat()) {
    case ShaderFormat::None: break;
    case ShaderFormat::SPIRV:
      desc.code = shader.spirv.data();
      desc.codeSize = shader.spirv.size();
      break;
    case ShaderFormat::DXIL:
      desc.code = shader.dxil.data();
      desc.codeSize = shader.dxil.size();
      break;
    case ShaderFormat::MSL:
      log::Error("Metal shaders are not built yet");
      return false;
  }
  out = device.CreateShader(desc);
  if (!out.IsValid()) log::Error("Could not create shader '{}'", shader.name);
  return out.IsValid();
}

}  // namespace ssx::rhi
