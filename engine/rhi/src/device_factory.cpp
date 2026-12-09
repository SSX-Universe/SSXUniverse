#include "ssx/core/log.h"
#include "ssx/rhi/device.h"

#include <string>

namespace ssx::rhi {

std::unique_ptr<Device> CreateNullDevice(const DeviceDesc& desc);
std::unique_ptr<Device> CreateSdlGpuDevice(const DeviceDesc& desc);

const char* BackendName(Backend backend) {
  switch (backend) {
    case Backend::Null: return "null";
    case Backend::SdlGpu: return "sdlgpu";
    case Backend::Software: return "software";
  }
  return "unknown";
}

bool ParseBackend(std::string_view text, Backend& out) {
  for (Backend b : {Backend::Null, Backend::SdlGpu, Backend::Software}) {
    if (text == BackendName(b)) {
      out = b;
      return true;
    }
  }
  return false;
}

std::unique_ptr<Device> CreateDevice(const DeviceDesc& desc) {
  switch (desc.backend) {
    case Backend::Null: return CreateNullDevice(desc);
    case Backend::SdlGpu: return CreateSdlGpuDevice(desc);
    case Backend::Software:
      log::Error("The software renderer is not built yet (ROADMAP Phase 11)");
      return nullptr;
  }
  return nullptr;
}

}  // namespace ssx::rhi
