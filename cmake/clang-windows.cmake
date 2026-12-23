# Toolchain for game modules that build with clang on Windows (the SSX 3 decomp: games/ssx3/module). From SSX3AR's
# scripts/clang-windows.cmake.
#
# SSX_LLVM_DIR names LLVM's bin folder (clang.exe, clang++.exe, lld-link.exe) and SSX_LLVM_VERSION its clang's version
# (games/ssx3/CMakeLists.txt finds both). The compiler's identity is given here
# instead of being detected: detection builds and runs a test program, which security software can hold while it
# scans unknown executables.
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR AMD64)

if(NOT SSX_LLVM_DIR AND DEFINED ENV{SSX_LLVM_DIR})
    set(SSX_LLVM_DIR "$ENV{SSX_LLVM_DIR}")
endif()
if(NOT SSX_LLVM_DIR)
    message(FATAL_ERROR "Set SSX_LLVM_DIR to LLVM's bin folder")
endif()
if(NOT SSX_LLVM_VERSION)
    set(SSX_LLVM_VERSION 23.1.7)
endif()
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES SSX_LLVM_DIR SSX_LLVM_VERSION)

set(CMAKE_C_COMPILER "${SSX_LLVM_DIR}/clang.exe")
set(CMAKE_CXX_COMPILER "${SSX_LLVM_DIR}/clang++.exe")
set(CMAKE_RC_COMPILER "${SSX_LLVM_DIR}/llvm-rc.exe")
set(CMAKE_AR "${SSX_LLVM_DIR}/llvm-ar.exe")
set(CMAKE_LINKER "${SSX_LLVM_DIR}/lld-link.exe")
set(CMAKE_MT "${SSX_LLVM_DIR}/llvm-mt.exe")

foreach(lang C CXX)
    set(CMAKE_${lang}_COMPILER_FORCED TRUE)
    set(CMAKE_${lang}_COMPILER_ID Clang)
    set(CMAKE_${lang}_COMPILER_VERSION ${SSX_LLVM_VERSION})
    set(CMAKE_${lang}_COMPILER_FRONTEND_VARIANT GNU)
    set(CMAKE_${lang}_SIMULATE_ID MSVC)
    set(CMAKE_${lang}_SIMULATE_VERSION 19.50)
    set(CMAKE_${lang}_COMPILER_TARGET x86_64-pc-windows-msvc)
    set(CMAKE_${lang}_COMPILER_ARCHITECTURE_ID x64)
    set(CMAKE_${lang}_PLATFORM_ID Windows)
    set(CMAKE_${lang}_COMPILER_ABI "")
    set(CMAKE_${lang}_SIZEOF_DATA_PTR 8)
    set(CMAKE_${lang}_ABI_COMPILED TRUE)
    set(CMAKE_${lang}_LINKER_ID LLD)
endforeach()
set(CMAKE_C_STANDARD_COMPUTED_DEFAULT 17)
set(CMAKE_CXX_STANDARD_COMPUTED_DEFAULT 17)
set(CMAKE_C_EXTENSIONS_COMPUTED_DEFAULT ON)
set(CMAKE_CXX_EXTENSIONS_COMPUTED_DEFAULT ON)

set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-fuse-ld=lld")
