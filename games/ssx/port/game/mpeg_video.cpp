// SSX's films, natively (mpeg_video.h; SSX 3's port's decoder): an MPEG-2 video decoder for the subset the game's MPC movies use.
//
// What it decodes (ISO 13818-2): sequence headers with their quantiser matrices, the sequence and picture coding
// extensions, quant matrix extensions, and frame pictures (I, P, B) with half-pel motion compensation, both coefficient
// tables (B.14 and B.15), MPEG-2 escapes, linear or non-linear quantiser scales and mismatch control. SSX's films are
// interlaced, unlike the later games', so their macroblocks can be predicted and transformed by field (frame_motion_type,
// dct_type) and use the alternate scan. Field pictures and dual prime aren't there (logged once if a stream asks).
// The VLC tables are Annex B's, written out as their bit strings.
#include "../core/sys_alloc.h"
#include "mpeg_video.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <memory>
#include <mutex>
#include <vector>

#include "../core/log.h"

namespace port {
namespace mpeg {
namespace {

// ---- VLC tables (Annex B) ----------------------------------------------------------------------------------------

struct Code {
    const char* bits;
    int value;
};

// Values that aren't numbers.
const int kEscape = -1000;
const int kStuffing = -1001;
const int kEob = -1002;

// B.1 macroblock_address_increment.
const Code kAddressIncrement[] = {
    {"1", 1}, {"011", 2}, {"010", 3}, {"0011", 4}, {"0010", 5}, {"00011", 6}, {"00010", 7}, {"0000111", 8},
    {"0000110", 9}, {"00001011", 10}, {"00001010", 11}, {"00001001", 12}, {"00001000", 13}, {"00000111", 14},
    {"00000110", 15}, {"0000010111", 16}, {"0000010110", 17}, {"0000010101", 18}, {"0000010100", 19},
    {"0000010011", 20}, {"0000010010", 21}, {"00000100011", 22}, {"00000100010", 23}, {"00000100001", 24},
    {"00000100000", 25}, {"00000011111", 26}, {"00000011110", 27}, {"00000011101", 28}, {"00000011100", 29},
    {"00000011011", 30}, {"00000011010", 31}, {"00000011001", 32}, {"00000011000", 33}, {"00000001000", kEscape},
    {"00000001111", kStuffing},
};

// Macroblock types (B.2, B.3, B.4) as flags.
enum {
    kIntra = 1,
    kPattern = 2,
    kBackward = 4,
    kForward = 8,
    kQuant = 0x10,
};
const Code kTypeI[] = {{"1", kIntra}, {"01", kIntra | kQuant}};
const Code kTypeP[] = {
    {"1", kForward | kPattern}, {"01", kPattern}, {"001", kForward}, {"00011", kIntra},
    {"00010", kForward | kPattern | kQuant}, {"00001", kPattern | kQuant}, {"000001", kIntra | kQuant},
};
const Code kTypeB[] = {
    {"10", kForward | kBackward}, {"11", kForward | kBackward | kPattern}, {"010", kBackward},
    {"011", kBackward | kPattern}, {"0010", kForward}, {"0011", kForward | kPattern}, {"00011", kIntra},
    {"00010", kForward | kBackward | kPattern | kQuant}, {"000011", kForward | kPattern | kQuant},
    {"000010", kBackward | kPattern | kQuant}, {"000001", kIntra | kQuant},
};

// B.9 coded_block_pattern.
const Code kPatternCodes[] = {
    {"111", 60}, {"1101", 4}, {"1100", 8}, {"1011", 16}, {"1010", 32}, {"10011", 12}, {"10010", 48}, {"10001", 20},
    {"10000", 40}, {"01111", 28}, {"01110", 44}, {"01101", 52}, {"01100", 56}, {"01011", 1}, {"01010", 61},
    {"01001", 2}, {"01000", 62}, {"001111", 24}, {"001110", 36}, {"001101", 3}, {"001100", 63}, {"0010111", 5},
    {"0010110", 9}, {"0010101", 17}, {"0010100", 33}, {"0010011", 6}, {"0010010", 10}, {"0010001", 18},
    {"0010000", 34}, {"00011111", 7}, {"00011110", 11}, {"00011101", 19}, {"00011100", 35}, {"00011011", 13},
    {"00011010", 49}, {"00011001", 21}, {"00011000", 41}, {"00010111", 14}, {"00010110", 50}, {"00010101", 22},
    {"00010100", 42}, {"00010011", 15}, {"00010010", 51}, {"00010001", 23}, {"00010000", 43}, {"00001111", 25},
    {"00001110", 37}, {"00001101", 26}, {"00001100", 38}, {"00001011", 29}, {"00001010", 45}, {"00001001", 53},
    {"00001000", 57}, {"00000111", 30}, {"00000110", 46}, {"00000101", 54}, {"00000100", 58}, {"000000111", 31},
    {"000000110", 47}, {"000000101", 55}, {"000000100", 59}, {"000000011", 27}, {"000000010", 39},
    {"000000001", 0},
};

// B.10 motion_code (its magnitude; a sign bit follows a nonzero one).
const Code kMotionCodes[] = {
    {"1", 0}, {"01", 1}, {"001", 2}, {"0001", 3}, {"000011", 4}, {"0000101", 5}, {"0000100", 6}, {"0000011", 7},
    {"000001011", 8}, {"000001010", 9}, {"000001001", 10}, {"0000010001", 11}, {"0000010000", 12},
    {"0000001111", 13}, {"0000001110", 14}, {"0000001101", 15}, {"0000001100", 16},
};

// B.12 and B.13 dct_dc_size.
const Code kDcLuma[] = {
    {"100", 0}, {"00", 1}, {"01", 2}, {"101", 3}, {"110", 4}, {"1110", 5}, {"11110", 6}, {"111110", 7},
    {"1111110", 8}, {"11111110", 9}, {"111111110", 10}, {"111111111", 11},
};
const Code kDcChroma[] = {
    {"00", 0}, {"01", 1}, {"10", 2}, {"110", 3}, {"1110", 4}, {"11110", 5}, {"111110", 6}, {"1111110", 7},
    {"11111110", 8}, {"111111110", 9}, {"1111111110", 10}, {"1111111111", 11},
};

// B.14 and B.15 DCT coefficients: run * 64 + level (a sign bit follows), or EOB or escape.
#define RL(run, level) ((run) * 64 + (level))
const Code kCoefShared[] = {
    // Codes of 13 bits and more with a run, in both tables.
    {"0000000010110", RL(1, 6)}, {"0000000010101", RL(1, 7)}, {"0000000010100", RL(2, 5)},
    {"0000000010011", RL(3, 4)}, {"0000000010010", RL(5, 3)}, {"0000000010001", RL(9, 2)},
    {"0000000010000", RL(10, 2)}, {"0000000011111", RL(22, 1)}, {"0000000011110", RL(23, 1)},
    {"0000000011101", RL(24, 1)}, {"0000000011100", RL(25, 1)}, {"0000000011011", RL(26, 1)},
    {"00000000011111", RL(0, 16)}, {"00000000011110", RL(0, 17)}, {"00000000011101", RL(0, 18)},
    {"00000000011100", RL(0, 19)}, {"00000000011011", RL(0, 20)}, {"00000000011010", RL(0, 21)},
    {"00000000011001", RL(0, 22)}, {"00000000011000", RL(0, 23)}, {"00000000010111", RL(0, 24)},
    {"00000000010110", RL(0, 25)}, {"00000000010101", RL(0, 26)}, {"00000000010100", RL(0, 27)},
    {"00000000010011", RL(0, 28)}, {"00000000010010", RL(0, 29)}, {"00000000010001", RL(0, 30)},
    {"00000000010000", RL(0, 31)}, {"000000000011000", RL(0, 32)}, {"000000000010111", RL(0, 33)},
    {"000000000010110", RL(0, 34)}, {"000000000010101", RL(0, 35)}, {"000000000010100", RL(0, 36)},
    {"000000000010011", RL(0, 37)}, {"000000000010010", RL(0, 38)}, {"000000000010001", RL(0, 39)},
    {"000000000010000", RL(0, 40)}, {"000000000011111", RL(1, 8)}, {"000000000011110", RL(1, 9)},
    {"000000000011101", RL(1, 10)}, {"000000000011100", RL(1, 11)}, {"000000000011011", RL(1, 12)},
    {"000000000011010", RL(1, 13)}, {"000000000011001", RL(1, 14)}, {"0000000000010011", RL(1, 15)},
    {"0000000000010010", RL(1, 16)}, {"0000000000010001", RL(1, 17)}, {"0000000000010000", RL(1, 18)},
    {"0000000000010100", RL(6, 3)}, {"0000000000011010", RL(11, 2)}, {"0000000000011001", RL(12, 2)},
    {"0000000000011000", RL(13, 2)}, {"0000000000010111", RL(14, 2)}, {"0000000000010110", RL(15, 2)},
    {"0000000000010101", RL(16, 2)}, {"0000000000011111", RL(27, 1)}, {"0000000000011110", RL(28, 1)},
    {"0000000000011101", RL(29, 1)}, {"0000000000011100", RL(30, 1)}, {"0000000000011011", RL(31, 1)},
    // 12 bits, in both.
    {"000000011100", RL(3, 3)}, {"000000010010", RL(4, 3)}, {"000000011110", RL(6, 2)}, {"000000010101", RL(7, 2)},
    {"000000010001", RL(8, 2)}, {"000000011111", RL(17, 1)}, {"000000011010", RL(18, 1)},
    {"000000011001", RL(19, 1)}, {"000000010111", RL(20, 1)}, {"000000010110", RL(21, 1)},
};
const Code kCoefB14[] = {
    {"10", kEob}, {"11", RL(0, 1)}, {"011", RL(1, 1)}, {"0100", RL(0, 2)}, {"0101", RL(2, 1)}, {"00101", RL(0, 3)},
    {"00111", RL(3, 1)}, {"00110", RL(4, 1)}, {"000110", RL(1, 2)}, {"000111", RL(5, 1)}, {"000101", RL(6, 1)},
    {"000100", RL(7, 1)}, {"0000110", RL(0, 4)}, {"0000100", RL(2, 2)}, {"0000111", RL(8, 1)}, {"0000101", RL(9, 1)},
    {"000001", kEscape}, {"00100110", RL(0, 5)}, {"00100001", RL(0, 6)}, {"00100101", RL(1, 3)},
    {"00100100", RL(3, 2)}, {"00100111", RL(10, 1)}, {"00100011", RL(11, 1)}, {"00100010", RL(12, 1)},
    {"00100000", RL(13, 1)}, {"0000001010", RL(0, 7)}, {"0000001100", RL(1, 4)}, {"0000001011", RL(2, 3)},
    {"0000001111", RL(4, 2)}, {"0000001001", RL(5, 2)}, {"0000001110", RL(14, 1)}, {"0000001101", RL(15, 1)},
    {"0000001000", RL(16, 1)}, {"000000011101", RL(0, 8)}, {"000000011000", RL(0, 9)}, {"000000010011", RL(0, 10)},
    {"000000010000", RL(0, 11)}, {"000000011011", RL(1, 5)}, {"000000010100", RL(2, 4)},
    {"0000000011010", RL(0, 12)}, {"0000000011001", RL(0, 13)}, {"0000000011000", RL(0, 14)},
    {"0000000010111", RL(0, 15)},
};
const Code kCoefB15[] = {
    {"0110", kEob}, {"10", RL(0, 1)}, {"010", RL(1, 1)}, {"110", RL(0, 2)}, {"00101", RL(2, 1)}, {"0111", RL(0, 3)},
    {"00111", RL(3, 1)}, {"000110", RL(4, 1)}, {"00110", RL(1, 2)}, {"000111", RL(5, 1)}, {"0000110", RL(6, 1)},
    {"0000100", RL(7, 1)}, {"11100", RL(0, 4)}, {"0000111", RL(2, 2)}, {"0000101", RL(8, 1)}, {"1111000", RL(9, 1)},
    {"000001", kEscape}, {"11101", RL(0, 5)}, {"000101", RL(0, 6)}, {"1111001", RL(1, 3)}, {"00100110", RL(3, 2)},
    {"1111010", RL(10, 1)}, {"00100001", RL(11, 1)}, {"00100101", RL(12, 1)}, {"00100100", RL(13, 1)},
    {"000100", RL(0, 7)}, {"00100111", RL(1, 4)}, {"11111100", RL(2, 3)}, {"11111101", RL(4, 2)},
    {"000000100", RL(5, 2)}, {"000000101", RL(14, 1)}, {"000000111", RL(15, 1)}, {"0000001101", RL(16, 1)},
    {"1111011", RL(0, 8)}, {"1111100", RL(0, 9)}, {"00100011", RL(0, 10)}, {"00100010", RL(0, 11)},
    {"00100000", RL(1, 5)}, {"0000001100", RL(2, 4)}, {"11111010", RL(0, 12)}, {"11111011", RL(0, 13)},
    {"11111110", RL(0, 14)}, {"11111111", RL(0, 15)},
};
#undef RL

// A table as a direct lookup on the next 16 bits: (length << 16) | (value + 0x8000), 0 for no code.
struct Lookup {
    port::sys_vector<uint32_t> entries;
    void add(const Code* codes, size_t count)
    {
        if (entries.empty()) entries.assign(1u << 16, 0);
        for (size_t i = 0; i < count; i++) {
            int len = (int)strlen(codes[i].bits);
            uint32_t code = 0;
            for (int b = 0; b < len; b++) code = (code << 1) | (uint32_t)(codes[i].bits[b] - '0');
            uint32_t first = code << (16 - len), n = 1u << (16 - len);
            for (uint32_t k = 0; k < n; k++) entries[first + k] = ((uint32_t)len << 16) | (uint32_t)(codes[i].value + 0x8000);
        }
    }
};

struct Tables {
    Lookup address, typeI, typeP, typeB, pattern, motion, dcLuma, dcChroma, b14, b15;
    Tables()
    {
#define ADD(l, t) l.add(t, sizeof(t) / sizeof(t[0]))
        ADD(address, kAddressIncrement);
        ADD(typeI, kTypeI);
        ADD(typeP, kTypeP);
        ADD(typeB, kTypeB);
        ADD(pattern, kPatternCodes);
        ADD(motion, kMotionCodes);
        ADD(dcLuma, kDcLuma);
        ADD(dcChroma, kDcChroma);
        ADD(b14, kCoefB14);
        ADD(b14, kCoefShared);
        ADD(b15, kCoefB15);
        ADD(b15, kCoefShared);
#undef ADD
    }
};

const Tables& tables()
{
    static const Tables t;
    return t;
}

const uint8_t kZigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48,
    41, 34, 27, 20, 13, 6,  7,  14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23,
    30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63,
};
// The alternate scan (figure 7-3), for interlaced pictures.
constexpr uint8_t kAlternateScan[64] = {
    0,  8,  16, 24, 1,  9,  2,  10, 17, 25, 32, 40, 48, 56, 57, 49, 41, 33, 26, 18, 3,  11, 4,  12, 19, 27, 34, 42, 50, 58, 35, 43,
    51, 59, 20, 28, 5,  13, 6,  14, 21, 29, 36, 44, 52, 60, 37, 45, 53, 61, 22, 30, 7,  15, 23, 31, 38, 46, 54, 62, 39, 47, 55, 63};

const uint8_t kDefaultIntraMatrix[64] = {
    8,  16, 19, 22, 26, 27, 29, 34, 16, 16, 22, 24, 27, 29, 34, 37, 19, 22, 26, 27, 29, 34,
    34, 38, 22, 22, 26, 27, 29, 34, 37, 40, 22, 26, 27, 29, 32, 35, 40, 48, 26, 27, 29, 32,
    35, 40, 48, 58, 26, 27, 29, 34, 38, 46, 56, 69, 27, 29, 35, 38, 46, 56, 69, 83,
};

const uint8_t kNonLinearScale[32] = {
    0,  1,  2,  3,  4,  5,  6,  7,  8,  10, 12, 14, 16, 18, 20, 22,
    24, 28, 32, 36, 40, 44, 48, 52, 56, 64, 72, 80, 88, 96, 104, 112,
};

// The 8x8 inverse DCT as two passes of the separable float transform.
struct Idct {
    float c[8][8];
    Idct()
    {
        for (int x = 0; x < 8; x++) {
            for (int u = 0; u < 8; u++) {
                float cu = u == 0 ? sqrtf(0.125f) : 0.5f;
                c[x][u] = cu * cosf((2.0f * x + 1.0f) * u * 3.14159265358979f / 16.0f);
            }
        }
    }
    void run(const int in[64], int out[64]) const
    {
        float tmp[64];
        for (int v = 0; v < 8; v++) {
            for (int x = 0; x < 8; x++) {
                float s = 0.0f;
                for (int u = 0; u < 8; u++) s += c[x][u] * (float)in[v * 8 + u];
                tmp[v * 8 + x] = s;
            }
        }
        for (int x = 0; x < 8; x++) {
            for (int y = 0; y < 8; y++) {
                float s = 0.0f;
                for (int v = 0; v < 8; v++) s += c[y][v] * tmp[v * 8 + x];
                int r = (int)floorf(s + 0.5f);
                out[y * 8 + x] = r < -256 ? -256 : r > 255 ? 255 : r;
            }
        }
    }
};

const Idct& idct()
{
    static const Idct t;
    return t;
}

inline uint8_t clamp8(int v)
{
    return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}

struct Frame {
    port::sys_vector<uint8_t> y, cb, cr;
};

struct Decoder {
    // On the system heap like its buffers (core/sys_alloc.h): a movie mustn't need room in the game's own heap.
    static void* operator new(size_t size) { return port::SysAllocator<char>().allocate(size); }
    static void operator delete(void* p) { port::SysAllocator<char>().deallocate(static_cast<char*>(p), 0); }

    int (*feed)(void*, void*, void*) = nullptr;
    void* feedArg = nullptr;
    void* mpeg = nullptr;

    // The stream: bytes fed so far that haven't been used, read from pos (in bits).
    port::sys_vector<uint8_t> data;
    size_t pos = 0;
    bool fedEnd = false;   // the feeder ran dry (it then sends sequence end codes)
    bool ended = false;    // a sequence end code was read
    bool broken = false;   // something this decoder can't decode

    // Sequence.
    int width = 0, height = 0, mbWidth = 0, mbHeight = 0;
    uint8_t intraMatrix[64], nonIntraMatrix[64];  // natural order

    // Picture.
    int codingType = 0;
    int fcode[2][2] = {{15, 15}, {15, 15}};
    int dcPrecision = 0, pictureStructure = 3, framePredFrameDct = 1, qScaleType = 0, intraVlcFormat = 0;
    int alternateScan = 0;

    // Slice and macroblock state.
    int quantScale = 0;
    int dcPred[3] = {0, 0, 0};
    int pmv[2][2][2] = {}; // the last vectors: [first, second][forward, backward][x, y]
    int lastType = 0;

    // Frames: the two references and the B picture being decoded.
    Frame frames[3];
    int past = -1, future = -1;  // reference frames (indices), -1 none
    bool futurePending = false;  // future not handed out yet
    int bFrame = -1;
    int outFrame = -1;           // the next picture to hand out

    // ---- the bitstream ----
    bool fill(size_t bytes)
    {
        // The game's feed always adds something, sequence end codes once its stream has run dry, so the end is
        // read from the stream (0xB7). A chunk can still round down to nothing, so only a long run of empty feeds
        // counts as the end (a feeder that has stopped).
        int empty = 0;
        while (data.size() * 8 < pos + bytes * 8 && !fedEnd) {
            size_t before = data.size();
            if (!feed) {
                fedEnd = true;
                break;
            }
            feed(mpeg, nullptr, feedArg);
            if (data.size() != before) {
                empty = 0;
            } else if (++empty >= 256) {
                fedEnd = true;
            }
        }
        return data.size() * 8 >= pos + bytes * 8;
    }
    void compact()
    {
        size_t bytes = pos >> 3;
        if (bytes > (1u << 20)) {
            data.erase(data.begin(), data.begin() + (ptrdiff_t)bytes);
            pos -= bytes << 3;
        }
    }
    uint32_t peek(int n)
    {
        // Up to 32 bits; past the end reads zeros. The stream is fed only as far as the bits read (as libmpeg asked
        // for more only when it ran out: the feeder may wait on the game's streaming).
        if (data.size() * 8 < pos + (size_t)n + 8 && !fedEnd) {
            fill(((size_t)n + 15) / 8);
        }
        uint32_t v = 0;
        size_t byte = pos >> 3;
        int shift = (int)(pos & 7);
        uint64_t w = 0;
        for (int i = 0; i < 5; i++) {
            w = (w << 8) | (byte + i < data.size() ? data[byte + i] : 0);
        }
        v = (uint32_t)((w << shift) >> (40 - n)) & (n == 32 ? 0xFFFFFFFFu : ((1u << n) - 1));
        return v;
    }
    uint32_t get(int n)
    {
        uint32_t v = peek(n);
        pos += (size_t)n;
        return v;
    }
    int vlc(const Lookup& t)
    {
        uint32_t e = t.entries[peek(16)];
        if (e == 0) {
            pos += 1;
            return kEob - 1;  // no such code
        }
        pos += e >> 16;
        return (int)(e & 0xFFFF) - 0x8000;
    }
    void align()
    {
        pos = (pos + 7) & ~(size_t)7;
    }
    // Moves to the next start code (00 00 01 xx) and returns xx, or -1 at the end of the stream.
    int next_start_code()
    {
        align();
        for (;;) {
            if (!fill(4)) {
                return -1;
            }
            size_t b = pos >> 3;
            if (data[b] == 0 && data[b + 1] == 0 && data[b + 2] == 1) {
                return data[b + 3];
            }
            pos += 8;
            if ((pos >> 3) % 65536 == 0) {
                compact();
            }
        }
    }

    // ---- headers ----
    void sequence_header()
    {
        pos += 32;
        width = (int)get(12);
        height = (int)get(12);
        get(4);  // aspect ratio
        get(4);  // frame rate
        get(18); // bit rate
        get(1);  // marker
        get(10); // vbv buffer size
        get(1);  // constrained parameters
        if (get(1)) {
            for (int i = 0; i < 64; i++) intraMatrix[kZigzag[i]] = (uint8_t)get(8);
        } else {
            memcpy(intraMatrix, kDefaultIntraMatrix, 64);
        }
        if (get(1)) {
            for (int i = 0; i < 64; i++) nonIntraMatrix[kZigzag[i]] = (uint8_t)get(8);
        } else {
            memset(nonIntraMatrix, 16, 64);
        }
        int mbw = (width + 15) / 16, mbh = (height + 15) / 16;
        if (mbw != mbWidth || mbh != mbHeight) {
            mbWidth = mbw;
            mbHeight = mbh;
            for (Frame& f : frames) {
                f.y.assign((size_t)mbw * 16 * mbh * 16, 16);
                f.cb.assign((size_t)mbw * 8 * mbh * 8, 128);
                f.cr.assign((size_t)mbw * 8 * mbh * 8, 128);
            }
            past = future = -1;
            futurePending = false;
        }
    }
    void extension()
    {
        pos += 32;
        int id = (int)get(4);
        if (id == 8) {  // picture coding
            fcode[0][0] = (int)get(4);
            fcode[0][1] = (int)get(4);
            fcode[1][0] = (int)get(4);
            fcode[1][1] = (int)get(4);
            dcPrecision = (int)get(2);
            pictureStructure = (int)get(2);
            get(1); // top field first
            framePredFrameDct = (int)get(1);
            get(1); // concealment motion vectors (only in intra pictures with them; not used by the movies)
            qScaleType = (int)get(1);
            intraVlcFormat = (int)get(1);
            alternateScan = (int)get(1);
        } else if (id == 3) {  // quant matrix
            if (get(1)) for (int i = 0; i < 64; i++) intraMatrix[kZigzag[i]] = (uint8_t)get(8);
            if (get(1)) for (int i = 0; i < 64; i++) nonIntraMatrix[kZigzag[i]] = (uint8_t)get(8);
        }
    }

    // ---- prediction and reconstruction ----
    static void predict_plane(const port::sys_vector<uint8_t>& ref, int stride, int planeH, int x, int y, int mvx, int mvy,
                              int size, uint8_t* out, bool average)
    {
        int ix = x + (mvx >> 1), iy = y + (mvy >> 1);
        int hx = mvx & 1, hy = mvy & 1;
        auto at = [&](int px, int py) -> int {
            px = px < 0 ? 0 : px >= stride ? stride - 1 : px;
            py = py < 0 ? 0 : py >= planeH ? planeH - 1 : py;
            return ref[(size_t)py * stride + px];
        };
        for (int j = 0; j < size; j++) {
            for (int i = 0; i < size; i++) {
                int px = ix + i, py = iy + j, v;
                if (!hx && !hy) v = at(px, py);
                else if (hx && !hy) v = (at(px, py) + at(px + 1, py) + 1) >> 1;
                else if (!hx && hy) v = (at(px, py) + at(px, py + 1) + 1) >> 1;
                else v = (at(px, py) + at(px + 1, py) + at(px, py + 1) + at(px + 1, py + 1) + 2) >> 2;
                uint8_t& o = out[j * size + i];
                o = average ? (uint8_t)((o + v + 1) >> 1) : (uint8_t)v;
            }
        }
    }

    // A field of a block, 'size' wide and half as high, from one field of the reference: y and mvy are in lines of a field.
    static void predict_field(const port::sys_vector<uint8_t>& ref, int stride, int planeH, int field, int x, int y, int mvx,
                              int mvy, int size, int outField, uint8_t* out, bool average)
    {
        const int ix = x + (mvx >> 1), iy = y + (mvy >> 1), hx = mvx & 1, hy = mvy & 1, lines = planeH / 2;
        auto at = [&](int px, int py) -> int {
            px = px < 0 ? 0 : px >= stride ? stride - 1 : px;
            py = py < 0 ? 0 : py >= lines ? lines - 1 : py;
            return ref[(size_t)(py * 2 + field) * stride + px];
        };
        for (int j = 0; j < size / 2; j++) {
            for (int i = 0; i < size; i++) {
                const int px = ix + i, py = iy + j;
                int v;
                if (!hx && !hy) v = at(px, py);
                else if (hx && !hy) v = (at(px, py) + at(px + 1, py) + 1) >> 1;
                else if (!hx && hy) v = (at(px, py) + at(px, py + 1) + 1) >> 1;
                else v = (at(px, py) + at(px + 1, py) + at(px, py + 1) + at(px + 1, py + 1) + 2) >> 2;
                uint8_t& o = out[(j * 2 + outField) * size + i];
                o = average ? (uint8_t)((o + v + 1) >> 1) : (uint8_t)v;
            }
        }
    }

    // A macroblock's vectors: one for the frame, or one for each of its fields and which field that is taken from.
    struct Motion {
        bool fields = false;
        int mv[2][2][2] = {}; // [field][forward, backward][x, y]
        int from[2][2] = {};
    };

    // The prediction of macroblock (mx, my) from the references the type names.
    void predict(int type, const Motion& m, int mx, int my, uint8_t py[256], uint8_t pcb[64], uint8_t pcr[64])
    {
        int stride = mbWidth * 16, cstride = mbWidth * 8, h = mbHeight * 16, ch = mbHeight * 8;
        bool any = false;
        for (int d = 0; d < 2; d++) {
            if (!(type & (d == 0 ? kForward : kBackward))) continue;
            int r = d == 0 ? (codingType == 3 ? past : future) : future;
            if (codingType == 2 && d == 0) r = future; // a P picture predicts from the latest reference
            if (r < 0) continue;
            const Frame& f = frames[r];
            if (m.fields) {
                for (int field = 0; field < 2; field++) {
                    const int vx = m.mv[field][d][0], vy = m.mv[field][d][1], from = m.from[field][d];
                    predict_field(f.y, stride, h, from, mx * 16, my * 8, vx, vy, 16, field, py, any);
                    predict_field(f.cb, cstride, ch, from, mx * 8, my * 4, vx / 2, vy / 2, 8, field, pcb, any);
                    predict_field(f.cr, cstride, ch, from, mx * 8, my * 4, vx / 2, vy / 2, 8, field, pcr, any);
                }
                any = true;
                continue;
            }
            int vx = m.mv[0][d][0], vy = m.mv[0][d][1];
            predict_plane(f.y, stride, h, mx * 16, my * 16, vx, vy, 16, py, any);
            int cx = vx / 2, cy = vy / 2;  // the chroma vector: half, truncated toward zero
            predict_plane(f.cb, cstride, ch, mx * 8, my * 8, cx, cy, 8, pcb, any);
            predict_plane(f.cr, cstride, ch, mx * 8, my * 8, cx, cy, 8, pcr, any);
            any = true;
        }
        if (!any) {
            memset(py, 128, 256);
            memset(pcb, 128, 64);
            memset(pcr, 128, 64);
        }
    }

    // ---- blocks ----
    bool block(int index, bool intra, int out[64])
    {
        const Tables& t = tables();
        int f[64];
        memset(f, 0, sizeof(f));
        const uint8_t* w = intra ? intraMatrix : nonIntraMatrix;
        int i = 0;
        int sum = 0;
        if (intra) {
            int c = index < 4 ? 0 : index - 3;
            int size = vlc(c == 0 ? t.dcLuma : t.dcChroma);
            if (size < 0) return false;
            int diff = 0;
            if (size > 0) {
                int bits = (int)get(size);
                diff = bits < (1 << (size - 1)) ? bits - (1 << size) + 1 : bits;
            }
            dcPred[c] += diff;
            f[0] = dcPred[c] * (8 >> dcPrecision);
            sum = f[0];
            i = 1;
        }
        const Lookup& table = (intra && intraVlcFormat) ? t.b15 : t.b14;
        bool first = !intra;
        for (;;) {
            int run, level;
            if (first && peek(1) == 1) {
                // The first coefficient of a non-intra block: "1s" is run 0, level 1 (B.14 note).
                pos += 1;
                run = 0;
                level = get(1) ? -1 : 1;
            } else {
                int v = vlc(table);
                if (v == kEob) break;
                if (v == kEscape) {
                    run = (int)get(6);
                    level = (int)get(12);
                    if (level >= 2048) level -= 4096;
                    if (level == 0) return false;
                } else if (v < 0) {
                    return false;
                } else {
                    run = v >> 6;
                    level = v & 63;
                    if (get(1)) level = -level;
                }
            }
            first = false;
            i += run;
            if (i > 63) return false;
            int p = alternateScan ? kAlternateScan[i] : kZigzag[i];
            int scale = qScaleType ? kNonLinearScale[quantScale] : quantScale * 2;
            int value;
            if (intra) {
                value = (level * 2 * scale * w[p]) / 32;
            } else {
                int k = level > 0 ? 1 : -1;
                value = ((level * 2 + k) * scale * w[p]) / 32;
            }
            value = value < -2048 ? -2048 : value > 2047 ? 2047 : value;
            f[p] = value;
            sum += value;
            i++;
        }
        if ((sum & 1) == 0) {
            f[63] += (f[63] & 1) ? -1 : 1;  // mismatch control
        }
        idct().run(f, out);
        return true;
    }

    // ---- motion vectors ----
    int motion_delta(int fc)
    {
        int code = vlc(tables().motion);
        if (code < 0) {
            broken = true;
            return 0;
        }
        if (code != 0 && get(1)) code = -code;
        int rsize = fc - 1;
        if (rsize == 0 || code == 0) return code;
        int residual = (int)get(rsize);
        int delta = ((code < 0 ? -code : code) - 1) * (1 << rsize) + residual + 1;
        return code < 0 ? -delta : delta;
    }
    // Reads vector r (of the first or second field) of direction d. Vectors of fields count their lines in fields, and are
    // kept as for the frame.
    void motion_vector(int r, int d, bool field)
    {
        for (int c = 0; c < 2; c++) {
            int fc = fcode[d][c];
            int rsize = fc - 1;
            int f = 1 << rsize;
            int low = -16 * f, high = 16 * f - 1, range = 32 * f;
            const bool halved = field && c == 1;
            int v = (halved ? pmv[r][d][c] >> 1 : pmv[r][d][c]) + motion_delta(fc);
            if (v < low) v += range;
            if (v > high) v -= range;
            pmv[r][d][c] = halved ? v * 2 : v;
        }
    }
    void motion_vectors(int d, Motion& m)
    {
        for (int r = 0; r < (m.fields ? 2 : 1); r++) {
            if (m.fields) m.from[r][d] = (int)get(1);
            motion_vector(r, d, m.fields);
            m.mv[r][d][0] = pmv[r][d][0];
            m.mv[r][d][1] = m.fields ? pmv[r][d][1] >> 1 : pmv[r][d][1];
        }
        if (!m.fields) memcpy(pmv[1][d], pmv[0][d], sizeof(pmv[1][d]));
    }

    // ---- macroblocks and slices ----
    void write_macroblock(Frame& out, int mx, int my, const uint8_t py[256], const uint8_t pcb[64],
                          const uint8_t pcr[64], const int blocks[6][64], int pattern, bool intra, bool fieldDct)
    {
        int stride = mbWidth * 16, cstride = mbWidth * 8;
        for (int b = 0; b < 4; b++) {
            bool coded = (pattern >> (5 - b)) & 1;
            int bx = (b & 1) * 8, by = (b >> 1) * 8;
            for (int j = 0; j < 8; j++) {
                const int line = fieldDct ? (b >> 1) + j * 2 : by + j;
                uint8_t* row = &out.y[(size_t)(my * 16 + line) * stride + mx * 16 + bx];
                for (int i = 0; i < 8; i++) {
                    int v = intra ? 0 : py[line * 16 + bx + i];
                    if (coded || intra) v += blocks[b][j * 8 + i];
                    row[i] = clamp8(v);
                }
            }
        }
        for (int b = 4; b < 6; b++) {
            bool coded = (pattern >> (5 - b)) & 1;
            port::sys_vector<uint8_t>& plane = b == 4 ? out.cb : out.cr;
            const uint8_t* pred = b == 4 ? pcb : pcr;
            for (int j = 0; j < 8; j++) {
                uint8_t* row = &plane[(size_t)(my * 8 + j) * cstride + mx * 8];
                for (int i = 0; i < 8; i++) {
                    int v = intra ? 0 : pred[j * 8 + i];
                    if (coded || intra) v += blocks[b][j * 8 + i];
                    row[i] = clamp8(v);
                }
            }
        }
    }

    void skipped(Frame& out, int address)
    {
        int mx = address % mbWidth, my = address / mbWidth;
        uint8_t py[256], pcb[64], pcr[64];
        static const int kNone[6][64] = {};
        int type;
        Motion mv;
        if (codingType == 2) {
            type = kForward;  // a P picture's skipped macroblock: the reference, no motion
            memset(pmv, 0, sizeof(pmv));
        } else {
            type = lastType & (kForward | kBackward);  // a B picture's: as the last macroblock, by the frame
            memcpy(mv.mv, pmv, sizeof(mv.mv));
        }
        predict(type, mv, mx, my, py, pcb, pcr);
        write_macroblock(out, mx, my, py, pcb, pcr, kNone, 0, false, false);
        dcPred[0] = dcPred[1] = dcPred[2] = 1 << (7 + dcPrecision);
    }

    void slice(Frame& out, int code)
    {
        const Tables& t = tables();
        pos += 32;
        int row = code - 1;
        quantScale = (int)get(5);
        while (get(1)) get(8);  // extra information
        dcPred[0] = dcPred[1] = dcPred[2] = 1 << (7 + dcPrecision);
        memset(pmv, 0, sizeof(pmv));
        int address = row * mbWidth - 1;
        bool firstInSlice = true;
        while (!broken) {
            if (peek(23) == 0) break;  // the next start code
            int increment = 0;
            for (;;) {
                int v = vlc(t.address);
                if (v == kEscape) {
                    increment += 33;
                } else if (v == kStuffing) {
                    continue;
                } else if (v <= 0) {
                    broken = true;
                    return;
                } else {
                    increment += v;
                    break;
                }
            }
            if (!firstInSlice) {
                for (int s = 1; s < increment; s++) {
                    if (address + s < mbWidth * mbHeight) skipped(out, address + s);
                }
            }
            address += increment;
            firstInSlice = false;
            if (address < 0 || address >= mbWidth * mbHeight) {
                broken = true;
                return;
            }
            int type = vlc(codingType == 1 ? t.typeI : codingType == 2 ? t.typeP : t.typeB);
            if (type <= 0) {
                broken = true;
                return;
            }
            Motion mv;
            bool fieldDct = false;
            if (!framePredFrameDct) {
                if (type & (kForward | kBackward)) {
                    const int motionType = (int)get(2);
                    if (motionType != 1 && motionType != 2) { // dual prime: only in streams without B pictures
                        broken = true;
                        return;
                    }
                    mv.fields = motionType == 1;
                }
                if (type & (kIntra | kPattern)) fieldDct = get(1) != 0;
            }
            if (type & kQuant) quantScale = (int)get(5);
            if (type & kForward) motion_vectors(0, mv);
            if (type & kBackward) motion_vectors(1, mv);
            int pattern = 0;
            if (type & kIntra) {
                pattern = 63;
            } else if (type & kPattern) {
                pattern = vlc(t.pattern);
                if (pattern < 0) {
                    broken = true;
                    return;
                }
            }
            bool intra = (type & kIntra) != 0;
            if (intra) {
                memset(pmv, 0, sizeof(pmv));
            } else {
                dcPred[0] = dcPred[1] = dcPred[2] = 1 << (7 + dcPrecision);
                if (codingType == 2 && !(type & kForward)) {
                    memset(pmv, 0, sizeof(pmv));  // no motion: the vectors start again
                    type |= kForward;  // predicted from the reference with a zero vector
                }
            }
            int blocks[6][64];
            for (int b = 0; b < 6; b++) {
                if ((pattern >> (5 - b)) & 1) {
                    if (!block(b, intra, blocks[b])) {
                        broken = true;
                        return;
                    }
                }
            }
            int mx = address % mbWidth, my = address / mbWidth;
            uint8_t py[256], pcb[64], pcr[64];
            if (!intra) predict(type, mv, mx, my, py, pcb, pcr);
            write_macroblock(out, mx, my, py, pcb, pcr, blocks, pattern, intra, fieldDct);
            lastType = type;
        }
    }

    // Decodes the picture whose header is next; returns the frame it went into, or -1.
    int picture()
    {
        pos += 32;
        get(10);  // temporal reference
        codingType = (int)get(3);
        get(16);  // vbv delay
        if (codingType == 2 || codingType == 3) get(4);  // full pel and f_code (MPEG-1; fixed in MPEG-2)
        if (codingType == 3) get(4);
        while (get(1)) get(8);
        if (mbWidth == 0 || codingType < 1 || codingType > 3) return -1;
        // The picture's extensions, then its slices.
        int target;
        if (codingType == 3) {
            target = 0;
            while (target == past || target == future) target++;
            bFrame = target;
        } else {
            target = 0;
            while (target == future || (target == past && past != future)) target++;
            // The new reference replaces the older one; the frame it lands in is neither reference.
        }
        for (;;) {
            int sc = next_start_code();
            if (sc == 0xB5) {
                extension();
                continue;
            }
            if (sc == 0xB2) {  // user data
                pos += 32;
                continue;
            }
            break;
        }
        static bool warned = false;
        if (!warned && (pictureStructure != 3)) {
            warned = true;
            PORT_LOGW("movie: a picture uses field structure, which isn't decoded");
        }
        broken = false;
        for (;;) {
            int sc = next_start_code();
            if (sc < 1 || sc > 0xAF) break;
            slice(frames[target], sc);
            if (broken) {
                static bool warnedBroken = false;
                if (!warnedBroken) {
                    warnedBroken = true;
                    PORT_LOGW("movie: a slice could not be decoded; the rest of it is left as it was");
                }
                broken = false;
                pos += 8;  // past the start code we stopped near, to find the next
            }
        }
        compact();
        return target;
    }

    // Advances until a picture is ready to hand out (outFrame), or the stream ends.
    void next_output()
    {
        outFrame = -1;
        while (outFrame < 0) {
            if (ended) {
                if (futurePending && future >= 0) {
                    futurePending = false;
                    outFrame = future;
                }
                return;
            }
            int sc = next_start_code();
            if (sc < 0 || sc == 0xB7) {
                ended = true;
                if (sc >= 0) pos += 32;
                continue;
            }
            if (sc == 0xB3) {
                sequence_header();
            } else if (sc == 0xB5) {
                extension();
            } else if (sc == 0x00) {
                int f = picture();
                if (f < 0) continue;
                if (codingType == 3) {
                    outFrame = f;
                } else {
                    if (futurePending && future >= 0) outFrame = future;
                    past = future;
                    future = f;
                    futurePending = true;
                }
            } else {
                pos += 32;  // GOP headers and anything else
            }
        }
    }

    void convert(int frame, uint8_t* out, int macroblocks)
    {
        const Frame& f = frames[frame];
        int stride = mbWidth * 16, cstride = mbWidth * 8;
        int count = mbWidth * mbHeight;
        if (macroblocks < count) count = macroblocks;
        for (int n = 0; n < count; n++) {
            // A column of macroblocks at a time.
            int mx = n / mbHeight, my = n % mbHeight;
            uint8_t* o = out + (size_t)n * 1024;
            for (int j = 0; j < 16; j++) {
                const uint8_t* yr = &f.y[(size_t)(my * 16 + j) * stride + mx * 16];
                const uint8_t* cbr = &f.cb[(size_t)(my * 8 + j / 2) * cstride + mx * 8];
                const uint8_t* crr = &f.cr[(size_t)(my * 8 + j / 2) * cstride + mx * 8];
                for (int i = 0; i < 16; i++) {
                    // ITU-R BT.601, video levels.
                    int c = 298 * (yr[i] - 16), d = cbr[i / 2] - 128, e = crr[i / 2] - 128;
                    o[0] = clamp8((c + 409 * e + 128) >> 8);
                    o[1] = clamp8((c - 100 * d - 208 * e + 128) >> 8);
                    o[2] = clamp8((c + 516 * d + 128) >> 8);
                    o[3] = 0x80;
                    o += 4;
                }
            }
        }
    }
};

std::mutex g_lock;
struct Entry {
    void* mpeg;
    std::unique_ptr<Decoder> decoder;
};
port::sys_vector<Entry> g_decoders; // a few at most (one a movie); the oldest goes when there are more

Decoder* find(void* mpeg)
{
    for (Entry& e : g_decoders) {
        if (e.mpeg == mpeg) return e.decoder.get();
    }
    return nullptr;
}

} // namespace

void create(void* mpeg)
{
    std::lock_guard<std::mutex> lock(g_lock);
    for (size_t i = 0; i < g_decoders.size(); i++) {
        if (g_decoders[i].mpeg == mpeg) {
            g_decoders.erase(g_decoders.begin() + (ptrdiff_t)i);
            break;
        }
    }
    if (g_decoders.size() >= 4) g_decoders.erase(g_decoders.begin());
    Entry e;
    e.mpeg = mpeg;
    e.decoder.reset(new Decoder());
    e.decoder->mpeg = mpeg;
    memcpy(e.decoder->intraMatrix, kDefaultIntraMatrix, 64);
    memset(e.decoder->nonIntraMatrix, 16, 64);
    g_decoders.push_back(std::move(e));
}

void destroy(void* mpeg)
{
    std::lock_guard<std::mutex> lock(g_lock);
    for (size_t i = 0; i < g_decoders.size(); i++) {
        if (g_decoders[i].mpeg == mpeg) {
            g_decoders.erase(g_decoders.begin() + (ptrdiff_t)i);
            return;
        }
    }
}

void set_feed(void* mpeg, int (*callback)(void*, void*, void*), void* arg)
{
    std::lock_guard<std::mutex> lock(g_lock);
    if (Decoder* d = find(mpeg)) {
        d->feed = callback;
        d->feedArg = arg;
    }
}

void add_stream(void* mpeg, const void* data, int size)
{
    // Called from inside the decoder's own feed (no lock: get_picture holds it).
    Decoder* d = find(mpeg);
    if (d && data && size > 0) {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        d->data.insert(d->data.end(), p, p + size);
    }
}

void get_picture(void* mpeg, void* out, int macroblocks)
{
    std::lock_guard<std::mutex> lock(g_lock);
    Decoder* d = find(mpeg);
    if (!d) return;
    if (d->outFrame < 0) d->next_output();
    if (d->outFrame >= 0 && out) d->convert(d->outFrame, static_cast<uint8_t*>(out), macroblocks);
    d->outFrame = -1;
}

void picture_size(void* mpeg, int* width, int* height)
{
    std::lock_guard<std::mutex> lock(g_lock);
    Decoder* d = find(mpeg);
    *width = d ? d->mbWidth * 16 : 0;
    *height = d ? d->mbHeight * 16 : 0;
}

int is_end(void* mpeg)
{
    std::lock_guard<std::mutex> lock(g_lock);
    Decoder* d = find(mpeg);
    if (!d) return 1;
    // As libmpeg: the stream's end has been read and its last picture handed out.
    return d->ended && !d->futurePending && d->outFrame < 0 ? 1 : 0;
}

} // namespace mpeg
} // namespace port

