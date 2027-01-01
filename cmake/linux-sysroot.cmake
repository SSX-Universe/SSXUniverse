# Builds the Linux version for older systems than the one it is built on (docs/linux.md): with the headers and libraries of
# Ubuntu 22.04 that tools/linux/make_sysroot.py puts in a folder.
#
#   cmake -S . -B build/linux-release -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/linux-sysroot.cmake
#         -DSSX_SYSROOT=<that folder> -DSSX_LLVM_DIR=<clang's bin folder> -DCMAKE_BUILD_TYPE=Release
#
# It still counts as building for this machine, as the tests run here.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES SSX_SYSROOT SSX_LLVM_DIR)
if(NOT EXISTS "${SSX_SYSROOT}/made-from")
  message(FATAL_ERROR "Set SSX_SYSROOT to the folder made by tools/linux/make_sysroot.py")
endif()
get_filename_component(SSX_SYSROOT "${SSX_SYSROOT}" REALPATH)
set(CMAKE_SYSROOT "${SSX_SYSROOT}")
set(CMAKE_C_COMPILER "${SSX_LLVM_DIR}/clang")
set(CMAKE_CXX_COMPILER "${SSX_LLVM_DIR}/clang++")

# Programs of this machine, everything else of the old system's.
set(CMAKE_FIND_ROOT_PATH "${SSX_SYSROOT}")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(CMAKE_LIBRARY_ARCHITECTURE x86_64-linux-gnu)
set(ENV{PKG_CONFIG_SYSROOT_DIR} "${SSX_SYSROOT}")
set(ENV{PKG_CONFIG_LIBDIR} "${SSX_SYSROOT}/usr/lib/x86_64-linux-gnu/pkgconfig:${SSX_SYSROOT}/usr/share/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")

# The C++ library goes into the program and the modules, as the C++ runtime does on Windows: it is newer than the old
# system's. Only the C library, libcurl and OpenSSL are the player's own. No paths of the PC it is built on.
foreach(kind EXE SHARED MODULE)
  set(CMAKE_${kind}_LINKER_FLAGS_INIT "-fuse-ld=lld -static-libstdc++ -static-libgcc")
endforeach()
get_filename_component(ssx_source "${CMAKE_CURRENT_LIST_DIR}/.." REALPATH)
set(CMAKE_C_FLAGS_INIT "-ffile-prefix-map=${ssx_source}/= -ffile-prefix-map=${SSX_SYSROOT}/=/")
set(CMAKE_CXX_FLAGS_INIT "-ffile-prefix-map=${ssx_source}/= -ffile-prefix-map=${SSX_SYSROOT}/=/")
