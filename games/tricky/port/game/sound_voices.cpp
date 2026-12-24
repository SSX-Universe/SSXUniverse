// SSX Tricky: SSX 3's port's (games/ssx3/port/game), whose sound library is the same but for a few calls.
// The SPU2 and IOP voices of EA's sound library, played natively (see sound_native.h).
//
// SPU voices (rendermode 8) play PS-ADPCM ("VAG", samplerep 5) from sound RAM the way the SPU2 did: 16-byte blocks
// of 28 samples, the loop points and the end given by the block flags (bit 2 marks the loop start, bit 0 the end of
// the sample, with bit 1 jumping back to the loop start instead of stopping), the pitch in 4.12 relative to 48 kHz.
// IOP voices (rendermode 0x100) play what snddrv.irx mixed on the IOP: each sample in IOP memory starts with a
// 16-byte header (byte 1 the samplerep, then the sustain start, the sustain end and the frame count as 32-bit
// words) and the frames follow, signed 8-bit (samplerep 9, all SSX 3 uses) or 16-bit PCM (samplerep 8); a sample
// with a sustain end of 1 or more loops from after that frame back to the sustain start, like the library's own
// looping unpacker (snd/mix/suplf). The pitch is in 4.12 relative to the IOP output rate.
//
// Both are mixed with linear interpolation, the gains ramped over each frame (the PS2 updated them at 100 Hz too).
// Not reproduced: the SPU2's ADSR (the library programs envelopes in software, through the volume), its Gaussian
// interpolation, and the hardware reverb / IOP effect sends (SSX 3 never turns an effect bus on).
#include <string.h>

#include <algorithm>
#include <vector>

#include "sound_native.h"

namespace port_sound {
namespace {

alignas(64) unsigned char gSpuRam[kSpuRamSize];
alignas(64) unsigned char gIopRam[kIopRamSize];

// PS-ADPCM prediction filters.
const int kFilter0[5] = { 0, 60, 115, 98, 122 };
const int kFilter1[5] = { 0, 0, -52, -55, -60 };

struct Gains {
    float left = 0.0f, right = 0.0f;         // what the library last set
    float prevLeft = 0.0f, prevRight = 0.0f; // what the last frame ended at
};

struct SpuVoice {
    bool keyed = false;  // keyed on and not stopped by the library
    bool ended = false;  // reached the end of its sample
    bool fading = false; // stopped: ramps to silence over one frame
    bool fresh = false;  // keyed on since the last frame: starts at its gains
    bool dry = true;     // the voice's dry output switch (SNDPLATFORM_setdrylevel)
    int start = 0;       // byte addresses in sound RAM
    int cur = 0;         // the block being played
    int loop = 0;
    bool decoded = false; // pcm holds the block at cur
    int pos = 28;         // the next sample of pcm
    unsigned char flags = 0;
    int hist1 = 0, hist2 = 0;
    short pcm[28];
    unsigned int pitch = 0x1000;
    double phase = 0.0;
    float s0 = 0.0f, s1 = 0.0f;
    Gains gains;
};

struct IopVoice {
    bool keyed = false;
    bool ended = false;
    bool fading = false;
    bool fresh = false;
    int offset = 0; // of the sample's header in IOP memory
    int rep = 0;
    int sustainstart = -1, sustainend = -1, total = 0;
    int pos = 0;
    unsigned int pitch = 0x1000;
    int rate = 24000;
    double phase = 0.0;
    float s0 = 0.0f, s1 = 0.0f;
    Gains gains;
};

SpuVoice gSpu[kSpuVoices];
IopVoice gIop[kIopVoices];

struct IopBlock {
    int offset;
    int size;
};
std::vector<IopBlock> gIopBlocks; // in address order

int read32(const unsigned char* p)
{
    return (int)((unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24));
}

// Decodes the block at v.cur (or ends the voice when it is outside sound RAM).
void spu_decode(SpuVoice& v)
{
    if (v.cur < 0 || v.cur + 16 > kSpuRamSize) {
        v.ended = true;
        return;
    }
    const unsigned char* block = gSpuRam + v.cur;
    int shift = block[0] & 0xF;
    int filter = block[0] >> 4;
    if (filter > 4) filter = 4;
    if (shift > 12) shift = 9; // as the SPU2 treats the reserved values
    v.flags = block[1];
    if (v.flags & 4) {
        v.loop = v.cur;
    }
    for (int i = 0; i < 28; i++) {
        int nibble = (block[2 + i / 2] >> ((i & 1) * 4)) & 0xF;
        int sample = (short)(nibble << 12) >> shift;
        sample += (v.hist1 * kFilter0[filter] + v.hist2 * kFilter1[filter] + 32) >> 6;
        sample = std::min(32767, std::max(-32768, sample));
        v.hist2 = v.hist1;
        v.hist1 = sample;
        v.pcm[i] = (short)sample;
    }
    v.decoded = true;
    v.pos = 0;
}

float spu_fetch(SpuVoice& v)
{
    if (v.ended) return 0.0f;
    if (v.pos >= 28) {
        if (v.decoded) {
            if (v.flags & 1) {
                if (!(v.flags & 2)) {
                    v.ended = true;
                    return 0.0f;
                }
                v.cur = v.loop;
            } else {
                v.cur += 16;
            }
        }
        spu_decode(v);
        if (v.ended) return 0.0f;
    }
    return v.pcm[v.pos++] * (1.0f / 32768.0f);
}

float iop_fetch(IopVoice& v)
{
    if (v.ended) return 0.0f;
    if (v.pos >= v.total) {
        v.ended = true;
        return 0.0f;
    }
    const unsigned char* data = gIopRam + v.offset + 16;
    float sample;
    if (v.rep == 9) {
        sample = (signed char)data[v.pos] * (1.0f / 128.0f);
    } else {
        sample = (short)(data[v.pos * 2] | (data[v.pos * 2 + 1] << 8)) * (1.0f / 32768.0f);
    }
    v.pos++;
    if (v.sustainend >= 1 && v.pos > v.sustainend) {
        v.pos = v.sustainstart >= 0 ? v.sustainstart : 0;
    }
    return sample;
}

// Mixes one voice: fetch gives the source samples, step is source samples per output sample.
template <typename Voice, typename Fetch>
void mix_voice(Voice& v, float* left, float* right, int frames, double step, bool audible, Fetch fetch)
{
    if (v.fresh) {
        v.gains.prevLeft = v.gains.left;
        v.gains.prevRight = v.gains.right;
        v.s0 = fetch(v);
        v.s1 = fetch(v);
        v.phase = 0.0;
        v.fresh = false;
    }
    float targetLeft = v.fading || !audible ? 0.0f : v.gains.left;
    float targetRight = v.fading || !audible ? 0.0f : v.gains.right;
    float gl = v.gains.prevLeft, gr = v.gains.prevRight;
    float dl = (targetLeft - gl) / frames, dr = (targetRight - gr) / frames;
    for (int i = 0; i < frames && !v.ended; i++) {
        float s = v.s0 + (v.s1 - v.s0) * (float)v.phase;
        gl += dl;
        gr += dr;
        left[i] += s * gl;
        right[i] += s * gr;
        v.phase += step;
        while (v.phase >= 1.0) {
            v.phase -= 1.0;
            v.s0 = v.s1;
            v.s1 = fetch(v);
            if (v.ended) break;
        }
    }
    v.gains.prevLeft = targetLeft;
    v.gains.prevRight = targetRight;
    if (v.fading) {
        v.fading = false; // faded out: idle until keyed on again
    }
}

} // namespace

// --- memory ---------------------------------------------------------------------------------------------------

bool spu_write(int address, const void* src, int size)
{
    if (address < 0 || size < 0 || address + size > kSpuRamSize) return false;
    memcpy(gSpuRam + address, src, size);
    return true;
}

bool iop_write(int address, const void* src, int size)
{
    int offset = address - kIopRamBase;
    if (offset < 0 || size < 0 || offset + size > kIopRamSize) return false;
    memcpy(gIopRam + offset, src, size);
    return true;
}

int iop_alloc(int size)
{
    if (size <= 0) return 0;
    size = (size + 0x3F) & ~0x3F;
    int start = 0;
    size_t i = 0;
    for (; i < gIopBlocks.size(); i++) {
        if (gIopBlocks[i].offset - start >= size) break;
        start = gIopBlocks[i].offset + gIopBlocks[i].size;
    }
    if (start + size > kIopRamSize) return 0;
    gIopBlocks.insert(gIopBlocks.begin() + i, IopBlock{ start, size });
    return kIopRamBase + start;
}

int iop_free(int address)
{
    int offset = address - kIopRamBase;
    for (size_t i = 0; i < gIopBlocks.size(); i++) {
        if (gIopBlocks[i].offset == offset) {
            gIopBlocks.erase(gIopBlocks.begin() + i);
            return 0;
        }
    }
    return -1;
}

void iop_reset()
{
    gIopBlocks.clear();
}

// --- SPU voices -----------------------------------------------------------------------------------------------

void spu_keyon(int voice, int address)
{
    if (voice < 0 || voice >= kSpuVoices) return;
    SpuVoice& v = gSpu[voice];
    v.keyed = true;
    v.ended = false;
    v.fading = false;
    v.fresh = true;
    v.start = v.cur = v.loop = address;
    v.decoded = false;
    v.pos = 28;
    v.flags = 0;
    v.hist1 = v.hist2 = 0;
}

void spu_keyoff(int voice)
{
    if (voice < 0 || voice >= kSpuVoices) return;
    SpuVoice& v = gSpu[voice];
    if (v.keyed && !v.ended && !v.fresh) v.fading = true;
    v.keyed = false;
}

void spu_setpitch(int voice, unsigned int pitch)
{
    if (voice >= 0 && voice < kSpuVoices) gSpu[voice].pitch = pitch;
}

void spu_setvol(int voice, float left, float right)
{
    if (voice < 0 || voice >= kSpuVoices) return;
    gSpu[voice].gains.left = left;
    gSpu[voice].gains.right = right;
}

void spu_setdry(int voice, bool on)
{
    if (voice >= 0 && voice < kSpuVoices) gSpu[voice].dry = on;
}

bool spu_playing(int voice)
{
    return voice >= 0 && voice < kSpuVoices && gSpu[voice].keyed && !gSpu[voice].ended;
}

int spu_curaddr(int voice)
{
    if (voice < 0 || voice >= kSpuVoices) return 0;
    return gSpu[voice].cur;
}

// --- IOP voices -----------------------------------------------------------------------------------------------

void iop_keyon(int voice, int address)
{
    if (voice < 0 || voice >= kIopVoices) return;
    IopVoice& v = gIop[voice];
    v.keyed = true;
    v.ended = false;
    v.fading = false;
    v.fresh = true;
    v.pos = 0;
    v.offset = address - kIopRamBase;
    if (v.offset < 0 || v.offset + 16 > kIopRamSize) {
        v.ended = true;
        return;
    }
    const unsigned char* header = gIopRam + v.offset;
    v.rep = header[1];
    v.sustainstart = read32(header + 4);
    v.sustainend = read32(header + 8);
    v.total = read32(header + 12);
    int bytes = v.rep == 8 ? 2 : 1;
    int room = (kIopRamSize - v.offset - 16) / bytes;
    if (v.total > room) v.total = room;
    if (v.total < 0 || (v.rep != 9 && v.rep != 8)) {
        v.ended = true; // a format snddrv.irx would have had to decode that SSX 3 never uses
    }
}

void iop_keyoff(int voice)
{
    if (voice < 0 || voice >= kIopVoices) return;
    IopVoice& v = gIop[voice];
    if (v.keyed && !v.ended && !v.fresh) v.fading = true;
    v.keyed = false;
}

void iop_setpitch(int voice, unsigned int pitch, int iopRate)
{
    if (voice < 0 || voice >= kIopVoices) return;
    gIop[voice].pitch = pitch;
    gIop[voice].rate = iopRate;
}

void iop_setvol(int voice, float left, float right)
{
    if (voice < 0 || voice >= kIopVoices) return;
    gIop[voice].gains.left = left;
    gIop[voice].gains.right = right;
}

bool iop_playing(int voice)
{
    return voice >= 0 && voice < kIopVoices && gIop[voice].keyed && !gIop[voice].ended;
}

int iop_curframe(int voice)
{
    if (voice < 0 || voice >= kIopVoices) return 0;
    return gIop[voice].pos;
}

// --- mixing ---------------------------------------------------------------------------------------------------

void voices_reset()
{
    for (SpuVoice& v : gSpu) v = SpuVoice();
    for (IopVoice& v : gIop) v = IopVoice();
}

void voices_mix(float* left, float* right, int frames, int rate)
{
    if (frames <= 0 || rate <= 0) return;
    for (SpuVoice& v : gSpu) {
        if ((!v.keyed && !v.fading) || v.ended) continue;
        double step = v.pitch * (48000.0 / 4096.0) / rate;
        mix_voice(v, left, right, frames, step, v.dry, spu_fetch);
    }
    for (IopVoice& v : gIop) {
        if ((!v.keyed && !v.fading) || v.ended) continue;
        double step = v.pitch * ((double)v.rate / 4096.0) / rate;
        mix_voice(v, left, right, frames, step, true, iop_fetch);
    }
}

} // namespace port_sound
