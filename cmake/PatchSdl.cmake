# A fix to SDL 3.4.20's Direct3D 12 backend, made in the fetched source before it is built. SDL swaps a command
# buffer's descriptor heaps only once one is exactly full, so a bind of several textures near the end writes past it
# (its own FIXME), and tables bound from the old heaps are not set again. A frame with very many draws (a race of 64
# riders) hits it. Drop this when SDL has its own fix.
function(ssx_patch_sdl source_dir)
  set(file "${source_dir}/src/gpu/d3d12/SDL_gpu_d3d12.c")
  file(READ "${file}" text)
  if(text MATCHES "SSX Universe:")
    return()
  endif()
  set(before "    /* Acquire GPU descriptor heaps if we haven't yet */
    if (commandBuffer->gpuDescriptorHeaps[0] == NULL) {
        D3D12_INTERNAL_SetGPUDescriptorHeaps(commandBuffer);
    }

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandles[MAX_TEXTURE_SAMPLERS_PER_STAGE]")
  set(after "    /* Acquire GPU descriptor heaps if we haven't yet */
    if (commandBuffer->gpuDescriptorHeaps[0] == NULL) {
        D3D12_INTERNAL_SetGPUDescriptorHeaps(commandBuffer);
    }

    /* SSX Universe: swap the heaps before a bind could run off the end of one, and bind everything again, as tables
       set from the old heaps are no longer valid (cmake/PatchSdl.cmake). */
    for (int heapIndex = 0; heapIndex < 2; heapIndex += 1) {
        D3D12DescriptorHeap *gpuHeap = commandBuffer->gpuDescriptorHeaps[heapIndex];
        if (gpuHeap->currentDescriptorIndex + 128 > gpuHeap->maxDescriptors) {
            D3D12_INTERNAL_SetGPUDescriptorHeaps(commandBuffer);
            commandBuffer->needVertexSamplerBind = true;
            commandBuffer->needVertexStorageTextureBind = true;
            commandBuffer->needVertexStorageBufferBind = true;
            commandBuffer->needFragmentSamplerBind = true;
            commandBuffer->needFragmentStorageTextureBind = true;
            commandBuffer->needFragmentStorageBufferBind = true;
            break;
        }
    }

    D3D12_CPU_DESCRIPTOR_HANDLE cpuHandles[MAX_TEXTURE_SAMPLERS_PER_STAGE]")
  string(REPLACE "\r\n" "\n" text "${text}")
  string(FIND "${text}" "${before}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "cmake/PatchSdl.cmake no longer matches SDL's source: check whether SDL has fixed it")
  endif()
  # The first match is the graphics bind; the compute one reads the same.
  string(LENGTH "${before}" length)
  math(EXPR rest "${at} + ${length}")
  string(SUBSTRING "${text}" 0 ${at} head)
  string(SUBSTRING "${text}" ${rest} -1 tail)
  set(text "${head}${after}${tail}")
  file(WRITE "${file}" "${text}")
endfunction()
