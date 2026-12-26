// EA's sound library platform layer (SNDPLATFORM_* / SNDDRV_*) for SSX, native: the counterpart of snd/ps2/snddrv.cpp
// (and what is in no other file), which is left out of the build (decomp/excluded_units.cmake). It follows them function
// by function, as SSX Tricky's port does its own (games/tricky/port/game/sound_platform.cpp). SSX's library is older
// still: it has two kinds of voices, the SPU2's and the software mixer's, and levels in bytes.
//
// What stays as it was: every function's contract with the library (the voice numbering, SPU voices first and then the
// mixer's; the return values; how a sound's pitch, volume and direction reach its voices; when ended voices are freed)
// and the bookkeeping of the SPU2's memory, so that what fits in it stays the same.
//
// What changes: no IOP, SIF or DMA; the SPU2's voices are played by the port's own (sound_voices.cpp), whose memory a
// download copies into at once, and the mixer's output goes to the host (sound_output.cpp). The SPU2's reverb is left
// out: only the software mixer's effect is heard.
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "common.h"
#include "snd_platform.h"
#include "snd_patch.h"
#include "snd_mix.h"

#include "../core/threads.h"
#include "sound_native.h"

extern "C" {
void MIX_create(MIXCONFIG* config);
void MIX_destroy(void);
void MIX_audio(short** output, int frames);
void MIX_play(int voice);
void MIX_setpitch(int voice, int pitch);
void MIX_setfxlevel(int voice, float level);
void MIX_settimemult(int voice, int value);
void MIX_setclip(int voice, int value);
void MIX_setlowpass(int voice, float part);
void MIX_sethighpass(int voice, int value);
void MIX_restorereverb(void);
void MIX_initreverb(int rate, const void* params);
void MIXI_clearfx(void);
void MIXI_rundelay(int frames);
void MIXI_fxsend(SNDMIXVOICE* voice, int frames, short* src, int offset);
void SNDI_mixervoicedone(int voice);
void SNDSYSI_timerservice(int rate);
void SNDI_aztospkrvol(int azimuth, signed char* levels);
void SNDPLATFORM_setvol(int key);
void SNDDRV_setcliplevel(int key, int value);
void SNDPLATFORM_lowpass(int key, int frequency);
void SNDPLATFORM_highpass(int key, int value);
int SNDPLATFORM_timemult(int key, int value);
int SNDPLATFORM_setfxlevel(int key, int bus);
}

SNDPLATSTATE SndDrvPs2 = {};
// The size of each reverb mode's work area, which the PS2 took from the sounds' memory.
int sndreverbmemsize[10] = { 0x10, 0x226C0, 0x21F40, 0x24840, 0x26FE0, 0x2ADE0, 0x2F6C0, 0x38040, 0x38040, 0x23C00 };
// The software effect's default parameters.
char snddrvdefaultfx[24] = { 70, 88, 0, 0, 4, 0, 0, -6, 0, 100, 64, 0, 0, 70, 64, 95, 0, 49, 76, 0, 0, 34, 76, 95 };

namespace {

// A piece of the SPU2's memory in use, in units of 64 bytes.
struct Block {
    int addr;
    int size;
};
constexpr int kMaxBlocks = 128; // the library's own limit (SNDSPUSTATE)

// What the native layer keeps beside SndDrvPs2, whose voices' levels it still uses.
struct Driver {
    bool initialised = false; // the sound frames run
    bool mixer = false;       // the software mixer was made
    int transfer = 0;         // the last download's id
    bool keyed[port_sound::kSpuVoices] = {};
    int fx_flags = 0;
    bool fx_set = false;
    int start = 0x141, end = 0x8000, reverb = 0x8000; // the memory's limits
    int num_blocks = 0;
    Block blocks[kMaxBlocks] = {};
};
Driver& g = *new Driver;

constexpr int kSliceFrames = 0x100; // the mixer's, at 48 kHz: 187.5 a second
short g_mix[2][kSliceFrames];

// The library's mutex: a recursive lock on a semaphore, as the PS2 built it. Never freed, so that the sound thread can't
// find it destroyed at exit.
struct SoundMutex {
    std::mutex m;
    std::condition_variable cv;
    bool taken = false;
    std::thread::id owner;
    int count = 0;
};
SoundMutex& g_mutex = *new SoundMutex;

int hw_voices() { return platsettings()->voicesspu; }

float level(int v) { return std::min(1.0f, std::max(-1.0f, v * (1.0f / 127.0f))); }

// A sound on the SPU2's voices that has ended frees them (iSNDserve, once the IOP no longer reported it as playing).
void free_ended_voices()
{
    for (int i = 0; i < hw_voices(); i++) {
        if (!g.keyed[i] || sndgs.chan[i].masterchan != -1 || port_sound::spu_playing(i)) continue;
        for (int c = 0; c < SndDrvPs2.voice[i].numchan; c++) {
            const int voice = sndgs.chan[i].voices[c];
            if (voice >= 0 && voice < hw_voices()) {
                g.keyed[voice] = false;
                port_sound::spu_keyoff(voice);
            }
            SNDVOICEI_free(voice);
        }
    }
}

// What the PS2's sound thread did each time the IOP had played a half of its buffer (SNDDRV_thread).
void sound_frame(float* left, float* right, int frames)
{
    SNDI_mutexlock();
    if (!g.initialised || !sndgs.installed) {
        SNDI_mutexunlock();
        return;
    }
    SNDSYSI_timerservice(0xBB);
    free_ended_voices();
    if (g.mixer) {
        // the mixer's first output is the right speaker's (the second half of the IOP's block)
        short* outputs[2] = { g_mix[0], g_mix[1] };
        MIX_audio(outputs, frames);
        for (int f = 0; f < frames; f++) {
            left[f] += g_mix[1][f] * (1.0f / 32768.0f);
            right[f] += g_mix[0][f] * (1.0f / 32768.0f);
        }
    }
    port_sound::voices_mix(left, right, frames, platsettings()->outputrate);
    SNDI_mutexunlock();
}

// Keeps a gap within the memory and below the reverb's work area.
void clip(int& start, int& length)
{
    if (start < g.start) {
        length -= g.start - start;
        start = g.start;
    }
    length = std::min(length, std::min(g.end, g.reverb) - start);
}

} // namespace

// --- the library's mutex ----------------------------------------------------------------------------------------

extern "C" void SNDI_mutexalloc(void) {}
extern "C" void SNDI_mutexfree(void) {}

extern "C" void SNDI_mutexlock(void)
{
    std::unique_lock<std::mutex> lock(g_mutex.m);
    const std::thread::id me = std::this_thread::get_id();
    if (!g_mutex.taken || g_mutex.owner != me) {
        port::wait_or_leave(g_mutex.cv, lock, [] { return !g_mutex.taken; });
        g_mutex.taken = true;
        g_mutex.owner = me;
        g_mutex.count = 0;
    }
    g_mutex.count++;
}

extern "C" void SNDI_mutexunlock(void)
{
    std::lock_guard<std::mutex> lock(g_mutex.m);
    if (g_mutex.taken && g_mutex.owner == std::this_thread::get_id() && --g_mutex.count == 0) {
        g_mutex.taken = false;
        g_mutex.cv.notify_one();
    }
}

// --- effects ----------------------------------------------------------------------------------------------------

// The reverb asked for: its work area takes the top of the sounds' memory.
extern "C" void SNDDRV_reverbmode(int type, int depth, int param)
{
    if (static_cast<unsigned int>(type) < 2) {
        type = 0;
    } else if (type == 5) {
        type = 1;
    } else if (type == 10) {
        type = 2;
    } else if (type == 20) {
        type = 3;
    } else if (type == 30) {
        type = 4;
    } else if (type == 40) {
        type = 5;
    } else if (type == 50) {
        type = 6;
    } else if (type == 100) {
        type = 9;
    } else if (type == 110) {
        type = 8;
    } else if (type == 120) {
        type = 7;
    }
    (void)depth;
    (void)param;
    if (type < 0 || type > 9) {
        type = 0; // the PS2 read past its table
    }
    g.reverb = (0x200000 - sndreverbmemsize[type]) >> 6;
}

// Sets an effect bus up: bit 6 of flags for the SPU2's reverb, bit 5 for the software mixer's effect.
extern "C" void SNDDRV_initfx(int flags, int type)
{
    SNDFXBUS* fx = &sndgs.fxbus[0];

    SNDSYS_entercritical();
    if (flags & 0x40) {
        SNDDRV_reverbmode(type, fx->param1, fx->param2);
    }
    if (flags & 0x20) {
        if (type == 0) {
            sndmix.sendfn = 0;
            sndmix.fxadd = 0;
            MIX_restorereverb();
        } else {
            MIX_initreverb(platsettings()->outputrate, type == 1 ? ps2_ptr_cast<const void*>(fx->param1) : snddrvdefaultfx);
            sndmix.sendfn = MIXI_fxsend;
            sndmix.fxadd = MIXI_rundelay;
        }
    }
    SNDSYS_leavecritical();
}

extern "C" int SNDDRV_resetfx(int flags)
{
    g.fx_flags = flags;
    g.fx_set = true;
    if (sndgs.installed) {
        SNDDRV_initfx(flags, sndgs.fxbus[flags & ~0xE0].type);
    }
    return 0;
}

extern "C" int SNDDRV_setfxbuslevel(int flags, int level)
{
    (void)flags;
    (void)level;
    return 0;
}

// --- starting and stopping --------------------------------------------------------------------------------------

extern "C" int SNDPLATFORM_init(void)
{
    g.start = 0x141;
    g.end = 0x8000;
    memset(g.keyed, 0, sizeof g.keyed);
    port_sound::voices_reset();
    SNDDRV_initfx(static_cast<signed char>(g.fx_flags | 0x40), sndgs.fxbus[0].type);
    for (int i = 0; i < platsettings()->numrendermodes; i++) {
        if (platsettings()->rendermode[i] & 4) {
            MIXCONFIG output = {};
            output.outputrate = platsettings()->outputrate;
            output.numvoices = platsettings()->voicesmaincpu;
            output.numoutputs = 2;
            output.stopped = SNDI_mixervoicedone;
            MIX_create(&output);
            g.mixer = true;
            SndDrvPs2.iopbuffer = reinterpret_cast<char*>(g_mix); // set while there is a mixer
            break;
        }
    }
    g.initialised = true;
    const int rate = platsettings()->outputrate;
    port_sound::output_start(rate, rate == 24000 ? kSliceFrames / 2 : kSliceFrames, sound_frame);
    return 0;
}

extern "C" int SNDPLATFORM_restore(void)
{
    if (g.fx_set) {
        SNDDRV_initfx(0x60, 0);
    }
    while (sndgs.incritical != 0) {
        SNDSYS_leavecritical();
    }
    SNDI_mutexlock();
    g.initialised = false;
    sndgs.installed = 0;
    SNDI_mutexunlock();
    port_sound::output_stop();
    SNDI_mutexlock();
    port_sound::voices_reset();
    if (g.mixer) {
        MIX_destroy();
        g.mixer = false;
    }
    SndDrvPs2.iopbuffer = 0;
    g.num_blocks = 0;
    SNDI_mutexunlock();
    return 0;
}

// The PS2 sent the voices to the IOP here; the sound thread frees the ended ones itself.
extern "C" void iSNDserve(void) {}

// --- voices -----------------------------------------------------------------------------------------------------

// The voices a render mode can use.
extern "C" void SNDPLATFORM_getvoicerange(int rendermode, int* first, int* end)
{
    if (rendermode & 8) {
        *first = 0;
        *end = platsettings()->voicesspu;
    } else if (rendermode & 4) {
        *first = platsettings()->voicesspu;
        *end = sndgs.voicestotal;
    }
}

extern "C" int SNDPLATFORM_stop(int key)
{
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (plat->rendermode & 8) {
        for (i = 0; i < plat->numchan; i++) {
            int voice = chan->voices[i];

            if (voice >= 0 && voice < hw_voices()) {
                g.keyed[voice] = false;
                port_sound::spu_keyoff(voice);
            }
            SNDVOICEI_free(voice);
        }
    } else {
        for (i = 0; i < plat->numchan; i++) {
            MIX_stop(chan->voices[i] - platsettings()->voicesspu);
            SNDVOICEI_free(chan->voices[i]);
        }
    }
    return 0;
}

extern "C" int SNDPLATFORM_setpitch(int key)
{
    unsigned long long pitch;
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (plat->rendermode & 8) {
        pitch = (static_cast<unsigned long long>((chan->samplerate << 12) / 48000) * chan->finalpitch) >> 12;

        if (pitch >= 0x4000) {
            pitch = 0x3FFF;
        }
        for (i = 0; i < plat->numchan; i++) {
            port_sound::spu_setpitch(chan->voices[i], static_cast<unsigned int>(pitch));
        }
    } else {
        pitch = (static_cast<unsigned long long>(chan->samplerate) << 16) / platsettings()->outputrate;
        pitch = (pitch * chan->finalpitch) >> 12;

        for (i = 0; i < plat->numchan; i++) {
            MIX_setpitch(chan->voices[i] - platsettings()->voicesspu, pitch);
        }
    }
    return 0;
}

// How much of a software voice goes into the effect; the SPU2's voices have none here.
extern "C" int SNDPLATFORM_setfxlevel(int key, int bus)
{
    (void)bus;
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (!(plat->rendermode & 8)) {
        for (i = 0; i < plat->numchan; i++) {
            MIX_setfxlevel(chan->voices[i] - platsettings()->voicesspu, chan->maincpufxlevel[0] * (1.0f / 127.0f));
        }
    }
    return 0;
}

extern "C" void SNDPLATFORM_setvol(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];
    int i;

    if (plat->rendermode & 8) {
        for (i = 0; i < plat->numchan; i++) {
            // the first of the two levels is the right speaker's
            const SNDPLATVOICE& v = SndDrvPs2.voice[chan->voices[i]];
            port_sound::spu_setvol(chan->voices[i], level(v.right * chan->finalvol / 127), level(v.left * chan->finalvol / 127));
        }
    } else {
        for (i = 0; i < plat->numchan; i++) {
            float levels[2];

            levels[0] = SndDrvPs2.voice[chan->voices[i]].left * (1.0f / 127.0f);
            levels[1] = SndDrvPs2.voice[chan->voices[i]].right * (1.0f / 127.0f);
            MIX_setvol(chan->voices[i] - platsettings()->voicesspu, chan->finalvol * (1.0f / 127.0f), levels);
        }
    }
}

extern "C" int SNDPLATFORM_timemult(int key, int value)
{
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];

    if (plat->rendermode & 4) {
        CHANPUB* chan = &sndgs.chan[key];

        for (int i = 0; i < plat->numchan; i++) {
            MIX_settimemult(chan->voices[i] - platsettings()->voicesspu, value);
        }
    }
    return 0;
}

extern "C" void SNDDRV_setcliplevel(int key, int value)
{
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];

    if (plat->rendermode & 4) {
        CHANPUB* chan = &sndgs.chan[key];

        for (int i = 0; i < plat->numchan; i++) {
            MIX_setclip(chan->voices[i] - platsettings()->voicesspu, value);
        }
    }
}

extern "C" void SNDPLATFORM_lowpass(int key, int frequency)
{
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];

    if (plat->rendermode & 4) {
        float part = frequency * (1.0f / (platsettings()->outputrate * 0.5f));
        CHANPUB* chan = &sndgs.chan[key];

        for (int i = 0; i < plat->numchan; i++) {
            MIX_setlowpass(chan->voices[i] - platsettings()->voicesspu, part);
        }
    }
}

extern "C" void SNDPLATFORM_highpass(int key, int value)
{
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];

    if (plat->rendermode & 4) {
        CHANPUB* chan = &sndgs.chan[key];

        for (int i = 0; i < plat->numchan; i++) {
            MIX_sethighpass(chan->voices[i] - platsettings()->voicesspu, value);
        }
    }
}

// Mirrors a pair of speaker levels into the quadrant of a direction, as snddrv.cpp does.
extern "C" void SNDDRV_mirrorgains(int angle, signed char* x, signed char* y, int dx, int dy)
{
    int deltaregion;
    int pointregion;
    int flip;

    if (dx < 0 && dy < 0) {
        deltaregion = dx < dy ? 1 : 2;
    } else if (dx >= 0 && dy >= 0) {
        deltaregion = dx < dy ? 2 : 1;
    } else {
        int ax = dx > -1 ? dx : -dx;

        if (dy < 0 ? -dy < ax : dy < ax) {
            deltaregion = 4;
        } else {
            deltaregion = 3;
        }
    }
    flip = 0;
    if (static_cast<unsigned int>(angle - 0x4000) < 0x8000) {
        pointregion = 4;
        if (*x < *y) {
            pointregion = 3;
        }
        if (deltaregion < 3) {
            flip = (pointregion == 3 && deltaregion == 2) ? 1 : 2;
        }
    } else {
        pointregion = 1;
        if (*x < *y) {
            pointregion = 2;
        }
        if (deltaregion >= 3) {
            flip = (pointregion == 2 && deltaregion == 3) ? 1 : 2;
        }
    }
    if (dx < 0) {
        *x *= -1;
    }
    if (dy < 0) {
        *y *= -1;
    }
    if (flip == 1) {
        *x *= -1;
    } else if (flip == 2) {
        *y *= -1;
    }
}

// Works out each voice's speaker levels from the sound's azimuth, then sets the volume.
extern "C" void SNDPLATFORM_set3dpos(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    SNDPLATVOICE* plat = &SndDrvPs2.voice[key];
    int i;

    if (platsettings()->outputchannels == 1) {
        for (i = 0; i < plat->numchan; i++) {
            SndDrvPs2.voice[chan->voices[i]].left = 0x5F;
            SndDrvPs2.voice[chan->voices[i]].right = 0x5F;
        }
        SNDPLATFORM_setvol(key);
        return;
    }
    if (plat->numchan == 1) {
        SNDI_aztospkrvol(chan->azimuth, &plat->left);
        if (plat->rendermode & 0x40) {
            SNDDRV_mirrorgains(chan->azimuth, &plat->right, &plat->left, plat->prevright, plat->prevleft);
            plat->prevright = plat->right;
            plat->prevleft = plat->left;
        }
    } else {
        for (i = 0; i < plat->numchan; i++) {
            if (plat->numchan == 2 && platsettings()->outputchannels == 2) {
                plat->azimuth[i] = 0;
            }
            SNDI_aztospkrvol(sndgs.srcchancfg3d[plat->numchan - 1][i] + plat->azimuth[i],
                          &SndDrvPs2.voice[chan->voices[i]].left);
        }
    }
    SNDPLATFORM_setvol(key);
}

// Gives a timbre in the SPU2's memory its sample's address. Those addresses are plain numbers, never references.
extern "C" int SNDPLATFORM_asyncresolvetimbre(SNDIPATCHHEADER* patch, char* mem, int* state)
{
    if (patch->rendermode & 8) {
        if (*state == 0) {
            *state = patch->sampleoffset[0];
        }
        *patch->paudioramaddr = static_cast<int>(reinterpret_cast<intptr_t>(mem)) + (patch->sampleoffset[0] - *state);
    }
    return 0;
}

extern "C" int SNDPLATFORM_playtimbre(SNDIPATCHHEADER* patch, int rendermode, void* bank, int voice, int timemult,
                                      int pad2, int lowpass, int highpass)
{
    CHANPUB* chan = &sndgs.chan[voice];
    SNDPLATVOICE* plat = &SndDrvPs2.voice[voice];
    int i;

    chan->samplerate = patch->samplerate;
    chan->frames = patch->totalframes;
    plat->numchan = patch->numchan;
    plat->rendermode = rendermode;
    for (i = 0; i < 2; i++) {
        plat->azimuth[i] = patch->azimuth[i];
    }
    if (plat->rendermode & 8) {
        SNDPLATFORM_setpitch(voice);
        SNDPLATFORM_set3dpos(voice);
        SNDPLATFORM_setfxlevel(voice, 0);
        for (i = 0; i < plat->numchan; i++) {
            SndDrvPs2.voice[chan->voices[i]].spuaddr = patch->paudioramaddr[0];
            if (i == 1) {
                SndDrvPs2.voice[chan->voices[1]].spuaddr += (chan->frames << 4) / 28u;
            }
            const int v = chan->voices[i];
            if (v >= 0 && v < hw_voices()) {
                g.keyed[v] = true;
                port_sound::spu_keyon(v, SndDrvPs2.voice[v].spuaddr);
            }
        }
    } else if (SndDrvPs2.iopbuffer == 0) {
        return -9;
    } else {
        for (i = 0; i < plat->numchan; i++) {
            MIX_playinit(chan->voices[i] - platsettings()->voicesspu, patch->samplerep, 1,
                          static_cast<char*>(bank) + patch->sampleoffset[i], patch->ptsdata[i], plat->numchan,
                          chan->frames, patch->sustainstart, patch->sustainend, i);
        }
        SNDPLATFORM_setpitch(chan->voices[0]);
        SNDPLATFORM_set3dpos(chan->voices[0]);
        SNDPLATFORM_setfxlevel(chan->voices[0], 0);
        SNDPLATFORM_timemult(chan->voices[0], timemult);
        SNDDRV_setcliplevel(chan->voices[0], pad2);
        SNDPLATFORM_lowpass(chan->voices[0], lowpass);
        SNDPLATFORM_highpass(chan->voices[0], highpass);
        for (i = 0; i < plat->numchan; i++) {
            MIX_play(chan->voices[i] - platsettings()->voicesspu);
        }
    }
    return 0;
}

// --- the SPU2's memory ------------------------------------------------------------------------------------------

extern "C" int SNDPLATFORM_download(const void* src, void* dest, int size)
{
    if (size > 0) {
        port_sound::spu_write(static_cast<int>(reinterpret_cast<intptr_t>(dest)), src, size);
    }
    if (++g.transfer == 0) {
        g.transfer = 1;
    }
    return g.transfer;
}

extern "C" int SNDPLATFORM_downloadcomplete(int transfer)
{
    (void)transfer;
    return 1;
}

// First fit, in units of 64 bytes, as snddrv.cpp had it. Returns the address, or null.
extern "C" void* SNDPLATFORM_memalloc(int size)
{
    if (g.num_blocks >= kMaxBlocks) {
        return 0;
    }
    size = (size + 63) >> 6;
    int at = g.start;
    for (int i = 0; i <= g.num_blocks; i++) {
        int start = at;
        int length = (i < g.num_blocks ? g.blocks[i].addr : g.end) - start;
        clip(start, length);
        if (length >= size) {
            for (int j = g.num_blocks; j > i; j--) {
                g.blocks[j] = g.blocks[j - 1];
            }
            g.blocks[i] = { start, size };
            g.num_blocks++;
            return reinterpret_cast<void*>(static_cast<intptr_t>(start) << 6);
        }
        if (i < g.num_blocks) {
            at = g.blocks[i].addr + g.blocks[i].size;
        }
    }
    return 0;
}

extern "C" int SNDPLATFORM_memfree(void* data)
{
    const int addr = static_cast<int>(reinterpret_cast<intptr_t>(data) >> 6);
    for (int i = 0; i < g.num_blocks; i++) {
        if (g.blocks[i].addr == addr) {
            g.num_blocks--;
            for (; i < g.num_blocks; i++) {
                g.blocks[i] = g.blocks[i + 1];
            }
            return 0;
        }
    }
    return -8;
}
