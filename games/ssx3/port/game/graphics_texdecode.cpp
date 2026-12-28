// Texture decoding for the native renderer: a texture manager record (cPS2TexMan, render/bxps2tex.cpp) as RGBA8.
//
// The texture manager keeps each texture as the game handed it over, in the form the PS2 uploaded to the GS: the
// texel format in tPS2TexInfo::mType (cPS2TexMan::AddTexture's eGMTexelFormat), the GS formats in mTex0. This
// file reads those bytes the way the GS would have read them out of its memory after the upload, so the picture
// is the one the PS2 showed:
//   0  PSMCT32: R, G, B, A bytes (alpha 0x80 = opaque)
//   8  PSMCT24: R, G, B bytes (alpha from TEXA: 0x80)
//   2  PSMCT16: 5-5-5-1, the colour bits shifted up by 3 as the GS expands them (alpha from TEXA: 0x80 either way)
//   9  PSMT8 (or PSMT8H, the same indices): one index a texel, rows of the given width
//   10 PSMT8 swizzled for an upload as PSMCT32 (shapes flagged 0x2000, and what cPS2TexMan::UploadMipLevels makes)
//   11 PSMT4: two texels a byte, the even one in the low nibble
//   12 PSMT4 swizzled for an upload as PSMCT32
// The two swizzled layouts are read with the same addressing as cPS2GraphicsMan::GetTexel (the game's own CPU read
// of them). Palettes are uploaded as a 16x16 (8x2 for 4-bit) PSMCT32 or PSMCT16 image with CSM1, so an 8-bit index
// finds its colour at the index with bits 3 and 4 swapped; 4-bit indices are not swapped.
//
// Values stay the GS's raw bytes (alpha 0x80 is 1.0): the renderer's shader does the GS's colour maths on them.
#include "render/bxps2tex.h"

#include <stdint.h>
#include <string.h>

#include "../vfs/game_files.h"
#include "graphics_native.h"

namespace {

// CSM1: the 8-bit index's palette entry (bits 3 and 4 swapped).
inline unsigned int csm1(unsigned int index)
{
    return (index & 0xE7) | ((index & 0x08) << 1) | ((index & 0x10) >> 1);
}

// A palette entry as RGBA bytes: 32-bit entries are R, G, B, A; 16-bit ones 5-5-5-1 (alpha 0x80 from TEXA).
inline void clut_colour(const uint8_t* clut, bool clut16, unsigned int entry, uint8_t* out)
{
    if (clut16) {
        unsigned int c = clut[entry * 2] | (clut[entry * 2 + 1] << 8);
        out[0] = (uint8_t)((c & 0x1F) << 3);
        out[1] = (uint8_t)(((c >> 5) & 0x1F) << 3);
        out[2] = (uint8_t)(((c >> 10) & 0x1F) << 3);
        out[3] = 0x80;
    } else {
        memcpy(out, clut + entry * 4, 4);
    }
}

// The byte offset (and nibble) of texel (x, y) of a swizzled 8-bit texture 2^TW wide (GetTexel's addressing).
inline int swizzled8_byte(int x, int y, int texWidth)
{
    int y2 = y & 2;
    int y4 = y & 4;
    int yy = ((y >> 6) << 5) + (((y & 0x3C) >> 1) + (y & 1));
    int x8 = x & 8;
    int xx = ((x >> 7) << 6) + (((x & 0x70) >> 1) + (((x & 7) ^ (y2 << 1)) ^ y4));
    int bit = (((yy * texWidth) / 2 + xx) << 5) + ((x8 << 1) + (y2 << 2));
    return bit >> 3;
}

// The bit offset of texel (x, y) of a swizzled 4-bit texture 2^TW wide (GetTexel's addressing).
inline int swizzled4_bit(int x, int y, int texWidth)
{
    int y2 = y & 2;
    int y4 = y & 4;
    int y70 = y & 0x70;
    int yy = ((y >> 7) << 5) + ((((x & 0x60) >> 2) + ((y & 0xC) >> 1)) + (y & 1));
    int x18 = x & 0x18;
    int xx = ((x >> 7) << 6) + ((y70 >> 1) + (((x & 7) ^ (y2 << 1)) ^ y4));
    return (((yy * texWidth) / 2 + xx) << 5) + (x18 + (y2 << 1));
}

// The GS's own addressing (PCSX2's GSLocalMemory tables), for the layouts GetTexel's arithmetic doesn't cover.
const int kBlock32[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23},
                            {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};
const int kColumn32[8][8] = {{0, 1, 4, 5, 8, 9, 12, 13},         {2, 3, 6, 7, 10, 11, 14, 15},
                             {16, 17, 20, 21, 24, 25, 28, 29}, {18, 19, 22, 23, 26, 27, 30, 31},
                             {32, 33, 36, 37, 40, 41, 44, 45}, {34, 35, 38, 39, 42, 43, 46, 47},
                             {48, 49, 52, 53, 56, 57, 60, 61}, {50, 51, 54, 55, 58, 59, 62, 63}};
const int kBlock4[8][4] = {{0, 2, 8, 10},    {1, 3, 9, 11},    {4, 6, 12, 14},   {5, 7, 13, 15},
                           {16, 18, 24, 26}, {17, 19, 25, 27}, {20, 22, 28, 30}, {21, 23, 29, 31}};
// PSMT4's nibble within a block for (x % 32, y % 16): rows 1, 3, 5, 7 are rows 0, 2, 4, 6 plus 16, rows 8-15 are
// rows 0-7 plus 256.
const int kColumn4Rows[4][32] = {
    {0, 8, 32, 40, 64, 72, 96, 104, 2, 10, 34, 42, 66, 74, 98, 106,
     4, 12, 36, 44, 68, 76, 100, 108, 6, 14, 38, 46, 70, 78, 102, 110},
    {65, 73, 97, 105, 1, 9, 33, 41, 67, 75, 99, 107, 3, 11, 35, 43,
     69, 77, 101, 109, 5, 13, 37, 45, 71, 79, 103, 111, 7, 15, 39, 47},
    {192, 200, 224, 232, 128, 136, 160, 168, 194, 202, 226, 234, 130, 138, 162, 170,
     196, 204, 228, 236, 132, 140, 164, 172, 198, 206, 230, 238, 134, 142, 166, 174},
    {129, 137, 161, 169, 193, 201, 225, 233, 131, 139, 163, 171, 195, 203, 227, 235,
     133, 141, 165, 173, 197, 205, 229, 237, 135, 143, 167, 175, 199, 207, 231, 239}};

inline int column4(int x, int y)
{
    int r = y & 15;
    return kColumn4Rows[(r & 7) >> 1][x & 31] + ((r & 1) ? 16 : 0) + ((r & 8) ? 256 : 0);
}

// The nibble address of PSMT4 texel (x, y) in a buffer bw 64-pixel units wide (pages 128 x 128).
inline int gs_addr4(int x, int y, int bw)
{
    int page = (y >> 7) * (bw >> 1) + (x >> 7);
    return page * 16384 + kBlock4[(y & 127) >> 4][(x & 127) >> 5] * 512 + column4(x, y);
}

// The PSMCT32 pixel at word address a of a buffer bw 64-pixel units wide (pages 64 x 32): its x and y.
inline void gs_pixel32(int a, int bw, int* x, int* y)
{
    static int blockX[32], blockY[32], colX[64], colY[64];
    static bool ready = false;
    if (!ready) {
        for (int by = 0; by < 4; by++)
            for (int bx = 0; bx < 8; bx++) {
                blockX[kBlock32[by][bx]] = bx;
                blockY[kBlock32[by][bx]] = by;
            }
        for (int cy = 0; cy < 8; cy++)
            for (int cx = 0; cx < 8; cx++) {
                colX[kColumn32[cy][cx]] = cx;
                colY[kColumn32[cy][cx]] = cy;
            }
        ready = true;
    }
    int page = a >> 11, block = (a >> 6) & 31, column = a & 63;
    *x = (page % bw) * 64 + blockX[block] * 8 + colX[column];
    *y = (page / bw) * 32 + blockY[block] * 8 + colY[column];
}

} // namespace

namespace port {
namespace gfx {

const ModPicture* mod_picture_of(const tPS2TexInfo* info)
{
    if (!info || !info->mData || info->mSize < 16) return nullptr;
    const uint8_t* data = static_cast<const uint8_t*>(info->mData);
    if (const ModPicture* picture = game_files().picture_of(data)) return picture;
    if (info->mType != 10) return nullptr;
    // One that cPS2TexMan::UploadMipLevels has put into the GS's order: the mark is in what were its first pixels.
    const int texWidth = 1 << info->mTex0.TW;
    uint8_t mark[16];
    for (int i = 0; i < 16; i++) {
        const int at = swizzled8_byte(i % texWidth, i / texWidth, texWidth);
        if (at < 0 || at >= info->mSize) return nullptr;
        mark[i] = data[at];
    }
    return game_files().picture_of(mark);
}

bool decode_texture(const tPS2TexInfo* info, int width, int height, uint8_t* out, int outWidth, int outHeight)
{
    if (!info || !info->mData || width <= 0 || height <= 0) {
        return false;
    }
    const uint8_t* data = static_cast<const uint8_t*>(info->mData);
    const uint8_t* clut = static_cast<const uint8_t*>(info->mCLUTData);
    bool clut16 = info->mTex0.CPSM == 2;
    int size = info->mSize;
    int texWidth = 1 << info->mTex0.TW;
    int format = info->mType;
    bool paletted = format == 9 || format == 10 || format == 11 || format == 12;
    if (paletted && !clut) {
        return false;
    }
    if (format != 0 && format != 2 && format != 8 && !paletted) {
        return false;
    }
    // Swizzled 4-bit textures that aren't square: their upload rectangle (in PSMCT32 words) and buffer widths.
    int rectW = 0, rectH = 0, rectBw = 1, readBw = 2;
    if (format == 12 && info->mTex0.TW != info->mTex0.TH) {
        rectW = texWidth >> 2;
        rectH = (1 << info->mTex0.TH) >> 1;
        rectBw = (rectW + 63) >> 6;
        readBw = info->mTex0.TBW > 0 ? (int)info->mTex0.TBW : 2;
        if (readBw & 1) readBw++; // PSMT4 pages are two units wide
    }
    for (int oy = 0; oy < outHeight; oy++) {
        int y = oy < height ? oy : height - 1;
        uint8_t* row = out + (size_t)oy * outWidth * 4;
        for (int ox = 0; ox < outWidth; ox++) {
            int x = ox < width ? ox : width - 1;
            uint8_t* px = row + ox * 4;
            px[0] = px[1] = px[2] = 0;
            px[3] = 0x80;
            int linear = y * width + x;
            switch (format) {
            case 0:
                if ((linear + 1) * 4 <= size) {
                    memcpy(px, data + linear * 4, 4);
                }
                break;
            case 8:
                if ((linear + 1) * 3 <= size) {
                    memcpy(px, data + linear * 3, 3);
                }
                break;
            case 2:
                if ((linear + 1) * 2 <= size) {
                    unsigned int c = data[linear * 2] | (data[linear * 2 + 1] << 8);
                    px[0] = (uint8_t)((c & 0x1F) << 3);
                    px[1] = (uint8_t)(((c >> 5) & 0x1F) << 3);
                    px[2] = (uint8_t)(((c >> 10) & 0x1F) << 3);
                }
                break;
            case 9:
                if (linear < size) {
                    clut_colour(clut, clut16, csm1(data[linear]), px);
                }
                break;
            case 10: {
                int at = swizzled8_byte(x, y, texWidth);
                if (at >= 0 && at < size) {
                    clut_colour(clut, clut16, csm1(data[at]), px);
                }
                break;
            }
            case 11:
                if (linear / 2 < size) {
                    unsigned int b = data[linear / 2];
                    clut_colour(clut, clut16, (linear & 1) ? (b >> 4) : (b & 0xF), px);
                }
                break;
            case 12: {
                if (rectW > 0) {
                    // A non-square 4-bit texture: cPS2TexMan::AddUploadPacket uploads it as a PSMCT32 rectangle a
                    // quarter as wide and half as high (square ones: half as wide, a quarter as high, which
                    // GetTexel's arithmetic below reads). Where the GS put each word decides the texel's nibble.
                    int n = gs_addr4(x, y, readBw);
                    int wx, wy;
                    gs_pixel32(n >> 3, rectBw, &wx, &wy);
                    if (wx < rectW && wy < rectH) {
                        int at = (wy * rectW + wx) * 4 + ((n & 7) >> 1);
                        if (at < size) {
                            unsigned int b = data[at];
                            clut_colour(clut, clut16, (n & 1) ? (b >> 4) : (b & 0xF), px);
                        }
                    }
                    break;
                }
                int bit = swizzled4_bit(x, y, texWidth);
                if (bit >= 0 && (bit >> 3) < size) {
                    unsigned int b = data[bit >> 3];
                    clut_colour(clut, clut16, (bit & 4) ? (b >> 4) : (b & 0xF), px);
                }
                break;
            }
            }
        }
    }
    return true;
}

} // namespace gfx
} // namespace port

// A texture of the mountain's has come in: a 128-byte header, with its format and size as a texture file's have them, and the
// pixels. Mods name them by their number (docs/plans/mod-format.md).
void portWorldTexture(int number, char* record)
{
    const uint8_t* const head = reinterpret_cast<const uint8_t*>(record);
    const int kind = head[0] & 0x7F, pixels = (head[4] | head[5] << 8) * (head[6] | head[7] << 8);
    if ((kind == 1 ? pixels / 2 : pixels) >= 16) port::game_files().mark_numbered((uint32_t)number, record + 128);
}
