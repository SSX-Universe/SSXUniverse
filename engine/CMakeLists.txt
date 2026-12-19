# Layer order, lowest first. A target may only link layers below it.
add_subdirectory(core)
add_subdirectory(platform)
add_subdirectory(rhi)
add_subdirectory(vfs)      # disc images and other file containers (platform)
add_subdirectory(install)  # install pipeline and importer interface (vfs)
add_subdirectory(render)
add_subdirectory(audio)    # the launcher's own sound; games mix theirs (core)
add_subdirectory(ui)
