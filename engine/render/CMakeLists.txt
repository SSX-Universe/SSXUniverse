add_library(ssx_render STATIC
  src/canvas.cpp
  src/font_atlas.cpp
)
target_include_directories(ssx_render PUBLIC include)
target_link_libraries(ssx_render PUBLIC ssx_rhi PRIVATE ssx_stb)
ssx_target_defaults(ssx_render)

# Shaders are compiled at build time and copied next to the executable by the app target.
ssx_add_shaders(ssx_shaders NAME ui SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui.hlsl")
add_dependencies(ssx_render ssx_shaders)
