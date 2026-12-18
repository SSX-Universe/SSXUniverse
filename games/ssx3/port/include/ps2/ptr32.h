// A 4-byte pointer for structures whose layout is fixed by the PS2 (disc file records, DMA data).
//
// Valid only for addresses below 4 GB, which every game-owned address is in this port (see
// compat.h). Behaves like T*: converts both ways, dereferences, indexes and does arithmetic.
#ifndef PS2_PTR32_H
#define PS2_PTR32_H

#include <stdint.h>

namespace ps2 {

// A game address always fits in 32 bits; one that doesn't (a pointer to a thread's stack, say) would be silently
// truncated, so storing it stops the program where it happens instead (the crash report shows the caller).
static inline uint32_t ptr32_addr(const void* p)
{
    uintptr_t a = (uintptr_t)p;
    if (a > 0xFFFFFFFFu) {
        __builtin_trap();
    }
    return (uint32_t)a;
}

template <class T>
struct ptr32 {
    uint32_t addr;

    ptr32() = default;
    ptr32(T* p) : addr(ptr32_addr(p)) {}
    ptr32(decltype(nullptr)) : addr(0) {}

    ptr32& operator=(T* p)
    {
        addr = ptr32_addr(p);
        return *this;
    }

    T* get() const { return (T*)(uintptr_t)addr; }
    operator T*() const { return get(); }
    T* operator->() const { return get(); }
    T& operator*() const { return *get(); }

    ptr32& operator++()
    {
        addr += sizeof(T);
        return *this;
    }
    ptr32 operator++(int)
    {
        ptr32 old = *this;
        addr += sizeof(T);
        return old;
    }
    ptr32& operator+=(intptr_t n)
    {
        addr += (uint32_t)(n * (intptr_t)sizeof(T));
        return *this;
    }
};

template <>
struct ptr32<void> {
    uint32_t addr;

    ptr32() = default;
    ptr32(void* p) : addr(ptr32_addr(p)) {}
    ptr32(decltype(nullptr)) : addr(0) {}
    void* get() const { return (void*)(uintptr_t)addr; }
    operator void*() const { return get(); }
};

static_assert(sizeof(ptr32<int>) == 4, "ptr32 must stay 4 bytes");

} // namespace ps2

#endif // PS2_PTR32_H
