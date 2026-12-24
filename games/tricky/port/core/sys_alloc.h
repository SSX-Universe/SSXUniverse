// Containers on the system heap, for the port's own large buffers.
//
// The game replaces the global operator new with its own fixed heap (bx/bx.cpp, the 192 MB dynamic heap), so a plain
// std::vector in the module lives there too. The renderer's per-frame buffers (megabytes of vertices and indices,
// growing and shrinking each frame) would take that room and fragment it; they belong to the port, not the game.
#pragma once

#include <stddef.h>
#include <stdlib.h>

#include <new>
#include <vector>

namespace port {

// The port's own heap (sys_alloc.cpp), freed as a whole when the module is unloaded.
void* sys_malloc(size_t size);
void* sys_calloc(size_t count, size_t size);
void sys_free(void* p);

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
        void* p = sys_malloc(n * sizeof(T) > 0 ? n * sizeof(T) : 1);
        if (!p) abort(); // the module builds without exceptions
        return static_cast<T*>(p);
    }
    void deallocate(T* p, size_t)
    {
        sys_free(p);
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

// The same without clearing what resize adds: for plain data that is filled straight after.
template <class T>
struct RawAllocator : SysAllocator<T> {
    template <class U>
    struct rebind {
        using other = RawAllocator<U>;
    };
    RawAllocator() = default;
    template <class U>
    RawAllocator(const RawAllocator<U>&)
    {
    }
    template <class U>
    void construct(U*)
    {
    }
    template <class U, class... A>
    void construct(U* p, A&&... a)
    {
        ::new ((void*)p) U(static_cast<A&&>(a)...);
    }
};

template <class T>
using raw_vector = std::vector<T, RawAllocator<T>>;

} // namespace port
