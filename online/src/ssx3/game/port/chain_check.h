// Copied from SSX Universe's SSX 3 port (games/ssx3/port/game/chain_check.h): changed only to run in SSX Online (// ONLINE:).
// Notices when the memory a decoded model chain was read from holds something else now.
//
// The model caches (graphics_model.cpp, graphics_char.cpp) are keyed by a chain's address, and the game loads other
// models over the old ones: a course streams in as the player rides, and the next event loads its own riders. Many
// chains start with the same tags and codes, so their first bytes don't tell them apart; a missed change draws the
// old model with the new one's bones. So a chain remembers every piece it was read from, and is checked whole, once
// a frame, when it is drawn.
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <functional>
#include <unordered_map>
#include "port/sys_alloc.h"
#include "port/graphics_native.h"

namespace ssx::online::ssx3::game {

namespace port {

class ChainCheck {
public:
    void clear() { mPieces.clear(); }

    // A piece of the chain, in the order it was followed: a tag before anything it points at.
    void add(const unsigned char* data, size_t size)
    {
        if (size > 0) mPieces.push_back({data, size, hash(data, size)});
    }

    // Whether every piece still holds what was read. In order, so a changed tag stops the check before the addresses
    // it used to hold are followed.
    bool same() const
    {
        for (const Piece& p : mPieces) {
            if (hash(p.data, p.size) != p.sum) return false;
        }
        return !mPieces.empty();
    }

private:
    struct Piece {
        const unsigned char* data;
        size_t size;
        uint64_t sum;
    };

    static uint64_t hash(const unsigned char* p, size_t n)
    {
        const uint64_t k = 0x9E3779B97F4A7C15ull;
        uint64_t a = n * k, b = ~a;
        for (; n >= 16; n -= 16, p += 16) {
            uint64_t x[2];
            memcpy(x, p, 16);
            a = (a ^ x[0]) * k;
            b = (b ^ x[1]) * k;
            a ^= a >> 29;
            b ^= b >> 31;
        }
        for (; n > 0; n--, p++) a = (a ^ *p) * k;
        return a ^ (b + (b << 7) + (b >> 3));
    }

    sys_vector<Piece> mPieces;
};

// Decoded chains by address, on the system heap (a course has tens of megabytes of them over an evening; in the game's
// own heap that room is missing from everything else). Chain has a ChainCheck named check and an unsigned lastFrame.
template <class Chain>
class ChainCache {
public:
    // Sized for a whole course, so that it never has to move its table during a race.
    ChainCache() : mChains(16384) {}

    // The chain decoded from data before, when it is still the same, or an empty one to fill with decoded false.
    Chain& get(const unsigned char* data, bool& decoded)
    {
        const unsigned frame = gfx::frame_count();
        if (frame != mFrame) {
            mFrame = frame;
            if (frame % kSweepEvery == 0) sweep(frame);
        }
        Chain& chain = mChains[(uintptr_t)data];
        decoded = chain.lastFrame == frame || chain.check.same();
        if (!decoded) chain = Chain();
        chain.lastFrame = frame;
        return chain;
    }

private:
    static const unsigned kSweepEvery = 600; // frames

    // Forgets what hasn't been drawn for a while (models of courses and events left behind).
    void sweep(unsigned frame)
    {
        for (auto it = mChains.begin(); it != mChains.end();) {
            it = frame - it->second.lastFrame > kSweepEvery * 6 ? mChains.erase(it) : std::next(it);
        }
    }

    std::unordered_map<uintptr_t, Chain, std::hash<uintptr_t>, std::equal_to<uintptr_t>,
                       SysAllocator<std::pair<const uintptr_t, Chain>>>
        mChains;
    unsigned mFrame = 0;
};

} // namespace port

} // namespace ssx::online::ssx3::game
