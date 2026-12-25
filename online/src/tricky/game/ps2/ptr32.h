// Copied from SSX 3's port (port/include/ps2/ptr32.h): changed only to run in SSX Online (// ONLINE:).
// 4-byte references: how the game keeps an address in 32 bits on a 64-bit machine.
//
// The PS2 game keeps addresses in 32-bit places: pointer fields of records it reads straight from disc files (and
// resolves in place), and ints that carry pointers through the code. Natively an address is 64 bits and memory can
// be anywhere, so such a place holds a reference instead of the address. A reference names:
//
//   [0, 0x10000)                 the value itself: null and small sentinels
//   [0x10000, 0x80000000)        game memory: an offset into the port's arena (port/core/arena.cpp), wherever the
//                                host reserved it
//   [0x80000000, 0xE0000000)     nothing; decoding one stops the game (most likely a raw 64-bit address cut to 32
//                                bits somewhere, which must go through the codec instead)
//   [0xE0000000, 0xF0000000)     the module's own image (its code and static data), relative to an anchor in it
//   [0xF0000000, 0xFFFF0000)     any other address, by table (thread stacks, the C runtime's heap)
//   [0xFFFF0000, 0xFFFFFFFF]     small negative values, sign-extended (-1 for none, and the like)
//
// Arena and image references keep the arithmetic the game does on them: offsets add, differences subtract and
// alignment masks work, because the arena's base and the image anchor are aligned. So a record field that holds a
// file offset until the loader adds the buffer's address to it ends up a valid reference.
//
// ps2::encode and ps2::decode convert; ps2::ptr32<T> is a 4-byte field that behaves like T*; ps2_ptr_cast
// (compat.h) is the cast the game's pointer-to-int and int-to-pointer conversions use. C units use ps2_encode and
// ps2_decode.
#ifndef PS2_PTR32_H
#define PS2_PTR32_H

#include <stdint.h>

// ONLINE: no C units here, and the codec is the copy's own, so that it never meets the game module's.
namespace ssx::online::tricky::game::ps2 {

constexpr uint32_t kRefRawLow = 0x10000;
constexpr uint32_t kRefArenaEnd = 0x80000000u;

// The arena's base, less kRefRawLow (0 before the arena exists), and how far arena references reach (0 before).
extern uintptr_t g_ref_arena_base;
extern uintptr_t g_ref_arena_span;

uint32_t encode_slow(const void* p);
void* decode_slow(uint32_t ref);

static inline uint32_t encode(const void* p)
{
    uintptr_t off = (uintptr_t)p - g_ref_arena_base;
    if (off - kRefRawLow < g_ref_arena_span) {
        return (uint32_t)off;
    }
    return encode_slow(p);
}

static inline void* decode(uint32_t ref)
{
    if (ref - kRefRawLow < kRefArenaEnd - kRefRawLow) {
        return (void*)(g_ref_arena_base + ref);
    }
    return decode_slow(ref);
}

template <class T>
struct ptr32 {
    uint32_t addr; // the reference

    ptr32() = default;
    ptr32(T* p) : addr(encode((const void*)p)) {}
    ptr32(decltype(nullptr)) : addr(0) {}

    ptr32& operator=(T* p)
    {
        addr = encode((const void*)p);
        return *this;
    }

    T* get() const { return (T*)decode(addr); }
    operator T*() const { return get(); }
    // What the game's static_cast to a derived class (or from void) does.
    template <class U>
    explicit operator U*() const { return static_cast<U*>(get()); }
    T* operator->() const { return get(); }
    T& operator*() const { return *get(); }

    ptr32& operator++()
    {
        *this = get() + 1;
        return *this;
    }
    ptr32 operator++(int)
    {
        ptr32 old = *this;
        *this = get() + 1;
        return old;
    }
    ptr32& operator+=(intptr_t n)
    {
        *this = get() + n;
        return *this;
    }
};

template <>
struct ptr32<void> {
    uint32_t addr;

    ptr32() = default;
    ptr32(void* p) : addr(encode(p)) {}
    ptr32(decltype(nullptr)) : addr(0) {}
    void* get() const { return decode(addr); }
    operator void*() const { return get(); }
    // What the game's static_cast<T*> of a void* field does.
    template <class U>
    explicit operator U*() const { return (U*)get(); }
};

static_assert(sizeof(ptr32<int>) == 4, "ptr32 must stay 4 bytes");

// The arena's place, once it is reserved (core/arena.cpp).
void set_ref_arena(void* base);

} // namespace ssx::online::tricky::game::ps2

#endif // PS2_PTR32_H
