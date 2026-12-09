add_library(ssx_ui STATIC
  src/context.cpp
  src/widgets.cpp
)
target_include_directories(ssx_ui PUBLIC include)
target_link_libraries(ssx_ui PUBLIC ssx_render)
ssx_target_defaults(ssx_ui)
