# Common compile settings for every first-party target.
function(ssx_target_defaults target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /Zc:__cplusplus /MP)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    # Runs that are ridden again have to come out the same on every machine, and a fused multiply-add rounds another way.
    target_compile_options(${target} PRIVATE -ffp-contract=off)
  endif()
endfunction()
