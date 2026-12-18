#pragma once

#include "ssx/core/types.h"

#include <memory>
#include <string>

// Loading game modules (ROADMAP Phase 6, docs/adr/0005-decomp-integration.md).
//
// Some modules run console code that keeps pointers in 32 bits (SSX 3's decomp). They are linked at a fixed base
// below 2 GB and need memory there too, so the launcher keeps a low window free from start-up: a slot for the
// module's library at moduleBase, then the window the module allocates from (committed as it grows).
namespace ssx::platform {

struct LowMemory {
  void* base = nullptr;  // the window after the module's slot
  u64 size = 0;
  u64 committed = 0;     // bytes at base committed by ReserveLowMemory
};

// Reserves the slot [moduleBase, moduleBase + moduleSlot) and as much of the address space after it, up to 2 GB, as
// it can (at least 256 MB), then commits the window's first `commit` bytes. Call first thing in main, before
// anything else allocates. Returns false where the platform has no such space (the window stays empty).
bool ReserveLowMemory(u64 moduleBase, u64 moduleSlot, u64 commit);
LowMemory GetLowMemory();
// Makes [address, address + size) of the window readable and writable.
bool CommitLowMemory(void* address, u64 size);

class DynamicLibrary {
public:
  virtual ~DynamicLibrary() = default;
  // The address of an exported symbol, or null.
  virtual void* Find(const char* name) = 0;
};

// A library's file name on this platform ("name.dll", "libname.so", ...).
std::string DynamicLibraryFileName(const std::string& name);

// Loads a library (UTF-8 path). inLowSlot: into the slot ReserveLowMemory kept, which only works for a library
// linked at that base; the slot can be used once.
std::unique_ptr<DynamicLibrary> LoadDynamicLibrary(const std::string& path, bool inLowSlot);

}  // namespace ssx::platform
