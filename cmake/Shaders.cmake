# Shader compilation: one HLSL source per shader, compiled by DXC at build time to
#   SPIR-V  (SDL_GPU on Vulkan)        <name>.vert.spv  / <name>.frag.spv
#   DXIL    (SDL_GPU on Direct3D 12)   <name>.vert.dxil / <name>.frag.dxil
# Sources must use SDL_GPU's binding layout (docs/adr/0002-sdl-gpu-backend.md).
# DXC comes with the Vulkan SDK; the DXIL it writes is signed, so D3D12 accepts it.
find_program(SSX_DXC dxc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
if(NOT SSX_DXC)
  message(FATAL_ERROR "dxc not found. Install the Vulkan SDK (it ships dxc) or add dxc to PATH.")
endif()

set(SSX_SHADER_OUT_DIR "${CMAKE_BINARY_DIR}/generated/shaders")

# ssx_add_shaders(<library> NAME <base> SOURCE <file.hlsl> [INCLUDES <what it includes>...])
# Expects entry points VSMain and PSMain. The bytecode is built into the library, so the program needs no shader files;
# ssx/rhi/embedded_shader.h gives the code access to it.
function(ssx_add_shaders target)
  cmake_parse_arguments(ARG "" "NAME;SOURCE" "INCLUDES" ${ARGN})
  foreach(stage vert frag)
    if(stage STREQUAL "vert")
      set(profile vs_6_0)
      set(entry VSMain)
    else()
      set(profile ps_6_0)
      set(entry PSMain)
    endif()
    set(spv "${SSX_SHADER_OUT_DIR}/${ARG_NAME}.${stage}.spv")
    set(dxil "${SSX_SHADER_OUT_DIR}/${ARG_NAME}.${stage}.dxil")
    add_custom_command(
      OUTPUT "${spv}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${SSX_SHADER_OUT_DIR}"
      COMMAND "${SSX_DXC}" -spirv -fspv-target-env=vulkan1.1 -T ${profile} -E ${entry} -Fo "${spv}" "${ARG_SOURCE}"
      DEPENDS "${ARG_SOURCE}" ${ARG_INCLUDES}
      COMMENT "DXC (SPIR-V) ${ARG_NAME}.${stage}"
      VERBATIM)
    # -Wno-ignored-attributes: the [[vk::...]] attributes only matter for SPIR-V.
    add_custom_command(
      OUTPUT "${dxil}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${SSX_SHADER_OUT_DIR}"
      COMMAND "${SSX_DXC}" -Wno-ignored-attributes -T ${profile} -E ${entry} -Fo "${dxil}" "${ARG_SOURCE}"
      DEPENDS "${ARG_SOURCE}" ${ARG_INCLUDES}
      COMMENT "DXC (DXIL) ${ARG_NAME}.${stage}"
      VERBATIM)
    foreach(format spv dxil)
      set(bytecode "${SSX_SHADER_OUT_DIR}/${ARG_NAME}.${stage}.${format}")
      add_custom_command(
        OUTPUT "${bytecode}.cpp"
        COMMAND "${CMAKE_COMMAND}" "-DINPUT=${bytecode}" "-DOUTPUT=${bytecode}.cpp" "-DNAME=kShader_${ARG_NAME}_${stage}_${format}" -P "${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake"
        DEPENDS "${bytecode}" "${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake"
        COMMENT "Embedding ${ARG_NAME}.${stage}.${format}"
        VERBATIM)
      target_sources(${target} PRIVATE "${bytecode}.cpp")
    endforeach()
  endforeach()
endfunction()
