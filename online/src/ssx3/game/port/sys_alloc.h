// The port's containers for its own large buffers (games/ssx3/port/core/sys_alloc.h). In SSX Online the game's heap
// is the program's, so they are plain vectors; raw_vector still leaves what resize adds as it is.
#pragma once

#include <stddef.h>

#include <memory>
#include <new>
#include <vector>

namespace ssx::online::ssx3::game::port {

template <class T>
using SysAllocator = std::allocator<T>;

template <class T>
using sys_vector = std::vector<T>;

template <class T>
struct RawAllocator : std::allocator<T> {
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

} // namespace ssx::online::ssx3::game::port
