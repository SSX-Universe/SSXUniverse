#pragma once

#include "ssx/core/types.h"

#include <memory>
#include <string>

// Loading game modules (ROADMAP Phase 6, docs/adr/0005-decomp-integration.md), and address space for a module's
// own allocator.
namespace ssx::platform {

// Reserves size bytes of address space, anywhere, unusable until committed. Null when it cannot.
void* ReserveAddressSpace(u64 size);
// Makes [address, address + size) of a reservation readable and writable.
bool CommitAddressSpace(void* address, u64 size);
// Gives a whole reservation back (the address ReserveAddressSpace returned).
void ReleaseAddressSpace(void* address);

// Asks the system to run the calling thread ahead of ordinary ones when they compete for a core, for threads whose
// delays show on screen.
void RaiseThreadPriority();

class DynamicLibrary {
public:
  virtual ~DynamicLibrary() = default;
  // The address of an exported symbol, or null.
  virtual void* Find(const char* name) = 0;
  // Unloads the library, waiting up to timeoutSeconds for threads of its own that are just ending. False when it is
  // still loaded then. Nothing found in it may be used afterwards. Without this call it stays loaded for good.
  virtual bool Unload(double timeoutSeconds) = 0;
};

// A library's file name on this platform ("name.dll", "libname.so", ...).
std::string DynamicLibraryFileName(const std::string& name);

// Loads a library (UTF-8 path).
std::unique_ptr<DynamicLibrary> LoadDynamicLibrary(const std::string& path);

}  // namespace ssx::platform
