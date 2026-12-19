add_library(ssx_rhi STATIC
  src/device_factory.cpp
  src/embedded_shader.cpp
  src/null/null_device.cpp
  src/sdlgpu/sdlgpu_device.cpp
)
target_include_directories(ssx_rhi PUBLIC include PRIVATE src)
target_link_libraries(ssx_rhi PUBLIC ssx_platform)
ssx_target_defaults(ssx_rhi)

# SDL_GPU is used only inside src/sdlgpu/ (docs/adr/0002-sdl-gpu-backend.md).
target_link_libraries(ssx_rhi PRIVATE ${SSX_SDL3_TARGET})
