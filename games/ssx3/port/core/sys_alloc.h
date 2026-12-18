// Containers on the system heap, for the port's own large buffers.
//
// The game replaces the global operator new with its own fixed heap (bx/bx.cpp, the 192 MB dynamic heap), so a plain
// std::vector in the module lives there too. The renderer's per-frame buffers (megabytes of vertices and indices,
// growing and shrinking each frame) would take that room and fragment it; they belong to the port, not the game.
#pragma once

#include <stddef.h>
#include <stdlib.h>

#include <vector>

namespace port {

template <class T>
struct SysAllocator {
    using value_type = T;
    SysAllocator() = default;
    template <class U>
    SysAllocator(const SysAllocator<U>&)
    {
    }
    T* allocate(size_t n)
    {
        void* p = malloc(n * sizeof(T) > 0 ? n * sizeof(T) : 1);
        if (!p) abort(); // the module builds without exceptions
        return static_cast<T*>(p);
    }
    void deallocate(T* p, size_t)
    {
        free(p);
    }
    template <class U>
    bool operator==(const SysAllocator<U>&) const
    {
        return true;
    }
    template <class U>
    bool operator!=(const SysAllocator<U>&) const
    {
        return false;
    }
};

template <class T>
using sys_vector = std::vector<T, SysAllocator<T>>;

} // namespace port
