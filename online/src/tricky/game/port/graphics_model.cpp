// Copied from SSX Tricky's port (games/tricky/port/game/graphics_model.cpp): changed only to run in SSX Online
// (// ONLINE:); the reading of a mesh's packet only.
#include "port/graphics_model.h"

#include <string.h>

namespace ssx::online::tricky::game::port::gfx {

namespace {

template <int N>
void read16(const uint32_t* p, int count, std::vector<ModelVertex>& vertices, int16_t (ModelVertex::*field)[N])
{
    if ((int)vertices.size() < count) vertices.resize(count);
    const int16_t* s = reinterpret_cast<const int16_t*>(p);
    for (int i = 0; i < count; i++) {
        for (int k = 0; k < N; k++) (vertices[i].*field)[k] = s[i * N + k];
    }
}

// ONLINE: one block of the chain; a batch can go on in the next, so the caller keeps the address.
bool decode_block(const uint32_t* w, size_t k, size_t words, Context& out, uint32_t& stAddress)
{
    Batch* batch = out.batches.empty() ? nullptr : &out.batches.back();
    while (k < words) {
        const uint32_t code = w[k++];
        const int cmd = (code >> 24) & 0x7F;
        const uint32_t num = (code >> 16) & 0xFF;
        if (cmd >= 0x60) { // UNPACK
            const int vn = (cmd >> 2) & 3, vl = cmd & 3;
            const uint32_t count = num ? num : 256;
            const size_t size = ((size_t)count * (vn + 1) * (32 >> vl) + 31) / 32;
            if (k + size > words) return false;
            const uint32_t* data = w + k;
            const int format = cmd & 0x0F; // vn and vl
            if (format == 0x0C && count == 2) { // V4-32: the GIF tag and the batch's counts
                out.batches.emplace_back();
                batch = &out.batches.back();
                batch->vertices.resize(data[0] & 0x7FFF);
            } else if (batch && format == 0x06) { // V2-8: the strips
                const uint8_t* b = reinterpret_cast<const uint8_t*>(data);
                for (uint32_t i = 0; i < count; i++) batch->strips.push_back(b[i * 2] / 3);
            } else if (batch && format == 0x05) { // V2-16: s and t
                read16<2>(data, (int)count, batch->vertices, &ModelVertex::st);
                stAddress = code & 0x3FF;
            } else if (batch && format == 0x09) { // V3-16: the normals or the positions, by where they go
                const uint32_t slot = (code & 0x3FF) - stAddress;
                if (slot == 1) read16<3>(data, (int)count, batch->vertices, &ModelVertex::normal);
                else if (slot == 2) read16<3>(data, (int)count, batch->vertices, &ModelVertex::pos);
            }
            k += size;
        } else if (cmd == 0x30 || cmd == 0x31) { // STROW, STCOL
            k += 4;
        } else if (cmd == 0x20) { // STMASK
            k += 1;
        } else if (cmd == 0x4A) { // MPG
            k += (size_t)(num ? num : 256) * 2;
        } else if (cmd == 0x50 || cmd == 0x51) { // DIRECT: not in model data
            return false;
        }
        // Everything else is the one word.
    }
    return true;
}

} // namespace

bool decode(const char* data, size_t size, Context& out)
{
    // ONLINE: the chain's tags (render/dmautil.cpp): CNT has its data behind it, RET the last of it; REF brings in a VU1
    // program or the texture's offset from elsewhere, which nothing here needs.
    enum { DMA_REFE = 0, DMA_CNT = 1, DMA_REF = 3, DMA_RET = 6, DMA_END = 7 };
    const uint32_t* w = reinterpret_cast<const uint32_t*>(data);
    const size_t words = size / 4;
    uint32_t stAddress = 0; // where the batch's texture coordinates went in VU1 memory
    for (size_t at = 0; at + 4 <= words;) {
        const uint32_t qwc = w[at] & 0xFFFF;
        const int id = (w[at] >> 28) & 7;
        if (id == DMA_REF) {
            at += 4;
            continue;
        }
        if (id != DMA_CNT && id != DMA_RET && id != DMA_END) return false;
        const size_t end = at + 4 + (size_t)qwc * 4;
        if (end > words || !decode_block(w, at + 2, end, out, stAddress)) return false;
        at = end;
        if (id != DMA_CNT) break;
    }
    for (const Batch& b : out.batches) {
        int total = 0;
        for (int n : b.strips) total += n;
        if (total > (int)b.vertices.size()) return false;
    }
    return !out.batches.empty();
}

} // namespace ssx::online::tricky::game::port::gfx
