add_library(ssx_render STATIC
  src/button_images.cpp
  src/button_pictures.cpp
  src/canvas.cpp
  src/font_atlas.cpp
)
target_include_directories(ssx_render PUBLIC include)
target_link_libraries(ssx_render PUBLIC ssx_rhi PRIVATE ssx_stb)
ssx_target_defaults(ssx_render)

ssx_add_shaders(ssx_render NAME ui SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/shaders/ui.hlsl")
