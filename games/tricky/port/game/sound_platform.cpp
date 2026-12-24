// EA's sound library platform layer (SNDPLATFORM_* / SNDDRV_*) for SSX Tricky, native: the counterpart of
// game/src/snd/ps2/snddrv.cpp, which is left out of the build (decomp/excluded_units.cmake). It follows that file
// function by function, as SSX 3's port does its own (games/ssx3/port/game/sound_platform.cpp, whose voices and output,
// sound_voices.cpp and sound_output.cpp, are copied here): Tricky's library is the older 7.23, with gains in shorts,
// a simpler mixer and no variable timer, so the layer itself is Tricky's.
//
// What stays as it was: every function's contract with the library (the voice numbering - SPU voices first, then the
// IOP CPU voices, then the software mixer's -, the return values, how a channel's pitch, volume and panning reach its
// voices, when ended voices are freed) and the sound memory bookkeeping (the segment table of SPU memory in 64-byte
// units, with the same limits), so the game's own accounting of that memory still adds up. The memory is real:
// sound_voices.cpp holds the 2 MB of sound RAM and the IOP's sound memory, and a download copies into them at once.
//
// What changes: no IOP, SIF, DMA, VU0 or scratchpad; the SPU and IOP voices are played by the port's own voices
// (sound_voices.cpp) and the mixer's output goes to the host (sound_output.cpp). At most 2 output channels (no DTS
// encoder, so S/PDIF DTS is treated as PCM), and no hardware or IOP reverb (its settings are kept, nothing plays them).
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "common.h"
#include "snddrv.h"
#include <string.h>

#include "../core/threads.h"
#include "sound_native.h"

#define VOICES_BEFORE_MIXER (sndgs.sso.set.voicesspu + sndgs.sso.set.voicesiopcpu)

// The unit's data, which other units use too (as in snddrv.cpp).
int snddrvbound = 0;
SNDPLATFORMSTATE SndDrvPs2 = { { 0 } };
int (*snddtsgetsizes)(int, int, int*, int*) = 0;
int (*snddtsinit)(int, int, char*) = 0;
int (*snddtsencode)(char**, int, char*) = 0;
char* snddrvmodulepath = const_cast<char*>("host0:");
unsigned char snddrvdefaultfx[24] = {
    'F', 'X', 0, 0, 4, 0, 0, 250,
    0, 100, 64, 0,
    0, 70, 64, 95,
    0, 49, 76, 0,
    0, 34, 76, 95,
};
int sndreverbmemsize[10] = { 16, 140992, 139072, 149568, 159712, 175584, 194240, 229440, 229440, 146432 };
int snddrvfxchanges = 0;
SNDDRVSOURCE sndspkrlayout0[6] = {
    { 0, 32767 }, { 0, 32767 }, { 0, 32767 }, { 0, 32767 }, { 0, 32767 }, { 0, 32767 },
};
SNDDRVSOURCE sndspkrlayout3[6] = {
    { -8192, 32767 }, { 0, 32767 }, { 8192, 32767 }, { 8192, 32767 }, { -8192, 32767 }, { 0, 0 },
};
SNDDRVSOURCE sndspkrlayout3swapped[6] = {
    { -8192, 32767 }, { 0, 32767 }, { 8192, 32767 }, { -8192, 32767 }, { 8192, 32767 }, { 0, 0 },
};
SNDDRVSOURCE sndspkrlayout5[4] = {
    { -8192, 32767 }, { 8192, 32767 }, { 8192, 32767 }, { -8192, 32767 },
};
SNDDRVSOURCE sndspkrlayout5swapped[4] = {
    { -8192, 32767 }, { 8192, 32767 }, { -8192, 32767 }, { 8192, 32767 },
};
int snddrvlastdma = 0;
static char sndlibauthortext[] = "SNDAUTHOR:  Dave Mercier, Thursday 05:15PM Aug 02, 2001, V7.23.00";
char* sndlibauthor = sndlibauthortext;

namespace {

// What the native layer keeps beside SndDrvPs2 (whose voice gains, segments and limits it still uses).
struct NativeDriver {
    signed char initialised; // the sound frames run (sndgs.installed on the PS2, checked by the thread)
    int transferid;          // the last download id
    bool spukeyed[2 * SPU_COREVOICES]; // the SPU voices keyed on (spuplayaddr != 0 on the PS2)
    bool iopkeyed[16];                 // the IOP voices likewise (iopcpuframe != -1)
    bool mixcreated;
    int spupitch[2 * SPU_COREVOICES];
};
NativeDriver gDrv;

static_assert(2 * SPU_COREVOICES <= port_sound::kSpuVoices, "the native SPU voices");
static_assert(16 <= port_sound::kIopVoices, "the native IOP voices");

// The software mixer's output, one buffer of 16-bit samples per output channel.
short gMixOut[6][MIX_MAXFRAMES];

// The library's mutex: a recursive lock on a semaphore, as the PS2 built it (SNDI_mutexalloc and friends). Never
// freed, so the sound thread can't find it destroyed at exit.
struct SoundMutex {
    std::mutex m;
    std::condition_variable cv;
    int sem = 1;
    std::thread::id owner;
    int count = 0;
};
SoundMutex& gMutex = *new SoundMutex;

float gain(int v)
{
    return std::min(1.0f, std::max(-1.0f, v * (1.0f / 127.0f)));
}

// Channel 0 is the right speaker and channel 1 the left (the SPU path put balances[1] in the left volume).
void to_stereo(const float* channels, float* left, float* right)
{
    if (sndgs.sso.set.outputchannels <= 1) {
        *left = *right = channels[0];
    } else {
        *left = channels[1];
        *right = channels[0];
    }
}

// SNDDRV_freeendedvoices: an SPU or IOP channel's master voice that has ended takes all of its channel's voices with
// it (the PS2 also waited 5 ticks after it was taken, for the IOP to have started it; natively it starts at once).
void free_ended_voices()
{
    int spu = sndgs.sso.set.voicesspu;
    for (int i = 0; i < spu; i++) {
        if (gDrv.spukeyed[i] && sndgs.chan[i].masterchan == -1 && !port_sound::spu_playing(i)) {
            for (int j = 0; j < sndgs.chan[i].numchan; j++) {
                int voice = sndgs.chan[i].voices[j];
                if (voice >= 0 && voice < spu) {
                    gDrv.spukeyed[voice] = false;
                    port_sound::spu_keyoff(voice);
                }
                SNDVOICEI_free(voice);
            }
        }
    }
    for (int i = 0; i < sndgs.sso.set.voicesiopcpu; i++) {
        CHANPUB* chan = &sndgs.chan[i + spu];
        if (gDrv.iopkeyed[i] && chan->masterchan == -1 && !port_sound::iop_playing(i)) {
            for (int j = 0; j < chan->numchan; j++) {
                int index = chan->voices[j] - spu;
                if (index >= 0 && index < sndgs.sso.set.voicesiopcpu) {
                    gDrv.iopkeyed[index] = false;
                    port_sound::iop_keyoff(index);
                }
                SNDVOICEI_free(chan->voices[j]);
            }
        }
    }
}

// One sound frame: what the PS2's sound thread did each time the IOP asked for the next buffer (SNDDRV_thread).
// Runs on the sound thread (sound_output.cpp).
void sound_frame(float* left, float* right, int frames)
{
    SNDI_mutexlock();
    if (!gDrv.initialised || !sndgs.installed) {
        SNDI_mutexunlock();
        return;
    }
    if (sndgs.profileenter != 0) {
        sndgs.profileenter();
    }
    SNDSYSI_timerservice(94); // 48000 / 512 times a second
    free_ended_voices();
    int channels = sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe;
    if (gDrv.mixcreated) {
        short* outputs[6];
        for (int i = 0; i < 6; i++) {
            outputs[i] = gMixOut[i];
        }
        MIX_audioslice(outputs, frames);
    }
    if (sndgs.profileleave != 0) {
        sndgs.profileleave();
    }
    port_sound::voices_mix(left, right, frames, sndgs.sso.set.outputrate);
    SNDI_mutexunlock();

    if (gDrv.mixcreated) {
        if (channels <= 1) {
            for (int f = 0; f < frames; f++) {
                float s = gMixOut[0][f] * (1.0f / 32768.0f);
                left[f] += s;
                right[f] += s;
            }
        } else {
            for (int f = 0; f < frames; f++) {
                left[f] += gMixOut[1][f] * (1.0f / 32768.0f);
                right[f] += gMixOut[0][f] * (1.0f / 32768.0f);
            }
        }
    }
}

} // namespace

// --- set-up ---------------------------------------------------------------------------------------------------

void SNDDRV_freegroupvoice(int voice)
{
    voice += sndgs.sso.set.voicesspu;
    voice += sndgs.sso.set.voicesiopcpu;
    SNDVOICEI_free(voice);
}

void SNDPLATFORM_getvoicerange(int rendermode, int* first, int* end)
{
    if (rendermode & RENDERMODE_SPU) {
        *first = 0;
        *end = sndgs.sso.set.voicesspu;
    } else if (rendermode & RENDERMODE_IOPCPU) {
        *first = sndgs.sso.set.voicesspu;
        *end = sndgs.sso.set.voicesspu + sndgs.sso.set.voicesiopcpu;
    } else if (rendermode & RENDERMODE_MAINCPU) {
        *first = sndgs.sso.set.voicesspu + sndgs.sso.set.voicesiopcpu;
        *end = sndgs.voicestotal;
    }
}

// As snddrv.cpp, but at most 2 output channels. The 48 SPU voices are what the SPU2 had: SndDrvPs2.voice has room for
// 96 voices in all, so that is the limit the library's tables set (48 + 16 + 32).
int SNDPLATFORM_outputcaps()
{
    sndgs.sso.cap.Unknown0C = 0;
    sndgs.sso.cap.outputratemax = 48000;
    sndgs.sso.cap.voicesmaincpumax = 32;
    sndgs.sso.cap.voicesiopcpumax = 16;
    sndgs.sso.cap.voicesspumax = 2 * SPU_COREVOICES;
    sndgs.sso.cap.outputratemin = 24000;
    sndgs.sso.cap.outputchannelsmin = 1;
    sndgs.sso.cap.outputchannelsmax = 2;
    sndgs.sso.set.outputspdifmode = SPDIF_PCM;
    sndgs.sso.cap.numrendermodes = 6;
    sndgs.sso.cap.rendermode[0] = RENDERMODE_SPU | RENDERMODE_PAN;
    sndgs.sso.cap.rendermode[1] = RENDERMODE_MAINCPU | RENDERMODE_PAN;
    sndgs.sso.cap.rendermode[2] = RENDERMODE_IOPCPU | RENDERMODE_PAN;
    sndgs.sso.cap.rendermode[3] = RENDERMODE_SPU | RENDERMODE_SURROUND;
    sndgs.sso.cap.rendermode[4] = RENDERMODE_MAINCPU | RENDERMODE_SURROUND;
    sndgs.sso.cap.rendermode[5] = RENDERMODE_IOPCPU | RENDERMODE_SURROUND;
    sndgs.sso.set.Unknown14 = 0;
    sndgs.sso.set.Unknown12 = 0;
    sndgs.sso.set.voicesmaincpu = 8;
    sndgs.sso.set.voicesiopcpu = 8;
    sndgs.sso.set.numrendermodes = 3;
    sndgs.sso.set.maxstreams = 8;
    sndgs.sso.set.rendermode[0] = RENDERMODE_SPU | RENDERMODE_PAN;
    sndgs.sso.set.rendermode[1] = RENDERMODE_MAINCPU | RENDERMODE_PAN;
    sndgs.sso.set.rendermode[2] = RENDERMODE_IOPCPU | RENDERMODE_PAN;
    sndgs.sso.set.outputrate = 48000;
    sndgs.sso.set.outputrateiopcpu = 48000;
    sndgs.sso.set.voicesspu = 2 * SPU_COREVOICES;
    sndgs.sso.set.loadiopmodules = 1;
    sndgs.sso.set.outputchannels = 2;
    sndgs.sso.set.iopmodulepath = snddrvmodulepath;
    sndgs.sso.set.routemaincpufxtoiopcpu = 0;
    sndgs.sso.set.resamplequality = 25;
    sndgs.sso.set.iopcpuresamplequality = 25;
    sndgs.sso.set.virtualspkrcfg3d[0][0] = AZIMUTH(0);
    sndgs.sso.set.virtualspkrcfg3d[1][0] = AZIMUTH(90);
    sndgs.sso.set.virtualspkrcfg3d[1][1] = AZIMUTH(270);
    sndgs.sso.set.virtualspkrcfg3d[2][0] = AZIMUTH(60);
    sndgs.sso.set.virtualspkrcfg3d[2][1] = AZIMUTH(180);
    sndgs.sso.set.virtualspkrcfg3d[2][2] = AZIMUTH(300);
    sndgs.sso.set.virtualspkrcfg3d[3][0] = AZIMUTH(45);
    sndgs.sso.set.virtualspkrcfg3d[3][1] = AZIMUTH(135);
    sndgs.sso.set.virtualspkrcfg3d[3][2] = AZIMUTH(225);
    sndgs.sso.set.virtualspkrcfg3d[3][3] = AZIMUTH(315);
    sndgs.sso.set.virtualspkrcfg3d[4][0] = AZIMUTH(0);
    sndgs.sso.set.virtualspkrcfg3d[4][1] = AZIMUTH(45);
    sndgs.sso.set.virtualspkrcfg3d[4][2] = AZIMUTH(135);
    sndgs.sso.set.virtualspkrcfg3d[4][3] = AZIMUTH(225);
    sndgs.sso.set.virtualspkrcfg3d[4][4] = AZIMUTH(315);
    return 0;
}

// As snddrv.cpp, with DTS dropped (no encoder) and the main CPU effect never routed to the IOP.
int SNDPLATFORM_outputset()
{
    SNDSYSSET set = sndgs.sso.set;
    int i;

    set.outputspdifmode &= ~SPDIF_DTS;
    if (set.outputspdifmode == 0) {
        set.outputspdifmode = SPDIF_PCM;
    }
    set.routemaincpufxtoiopcpu = 0;
    if (sndgs.installed) {
        sndgs.sso.set = sndgs.prevset;
        if (sndgs.prevset.outputspdifmode != set.outputspdifmode) {
            return 0;
        }
    }
    if (set.outputrate <= 24000) {
        set.outputrate = 24000;
    } else if (set.outputrate <= 36000) {
        set.outputrate = 36000;
    } else {
        set.outputrate = 48000;
    }
    if (set.outputrateiopcpu <= 24000) {
        set.outputrateiopcpu = 24000;
    } else if (set.outputrateiopcpu <= 36000) {
        set.outputrateiopcpu = 36000;
    } else {
        set.outputrateiopcpu = 48000;
    }
    if (set.outputspdifmode & SPDIF_PCM) {
        if (set.outputchannels >= 3) {
            set.outputchannels = 2;
        }
        set.outputlfe = 0;
    }
    if (set.dtsquality > 100) {
        set.dtsquality = 100;
    }
    if (set.outputchannels < sndgs.sso.cap.outputchannelsmin) {
        set.outputchannels = sndgs.sso.cap.outputchannelsmin;
    } else if (set.outputchannels > sndgs.sso.cap.outputchannelsmax) {
        set.outputchannels = sndgs.sso.cap.outputchannelsmax;
    }
    set.outputlfe = set.outputchannels == 5 ? 1 : 0;
    if (set.voicesmaincpu > sndgs.sso.cap.voicesmaincpumax) {
        set.voicesmaincpu = sndgs.sso.cap.voicesmaincpumax;
    }
    if (set.voicesiopcpu > sndgs.sso.cap.voicesiopcpumax) {
        set.voicesiopcpu = sndgs.sso.cap.voicesiopcpumax;
    }
    if (set.voicesspu > sndgs.sso.cap.voicesspumax) {
        set.voicesspu = sndgs.sso.cap.voicesspumax;
    }
    if (set.maxstreams > 32) {
        set.maxstreams = 32;
    }
    MIX_setresamplequality(set.resamplequality);
    if (sndgs.sso.set.fastramaddr != 0 && (set.fastramaddr & 15)) {
        set.fastramaddr = ((set.fastramaddr + 15) >> 4) << 4;
        set.fastramsize -= 16;
    }
    if (sndgs.installed) {
        sndgs.sso.set.resamplequality = set.resamplequality;
        sndgs.sso.set.iopcpuresamplequality = set.iopcpuresamplequality;
        if (sndgs.prevset.outputchannels != set.outputchannels) {
            sndgs.sso.set.outputchannels = set.outputchannels;
            for (i = 0; i < sndgs.voicestotal; i++) {
                if (sndgs.chan[i].status == 1 && sndgs.chan[i].masterchan < 0) {
                    SNDPLATFORM_set3dpos(i);
                }
            }
        }
    } else {
        sndgs.voicestotal = set.voicesmaincpu + set.voicesiopcpu + set.voicesspu;
        sndgs.sso.set = set;
    }
    return 0;
}

// The IOP's effect: nothing plays it natively. The PS2 also hooked the mixer's effect send for the IOP to run.
void SNDDRV_setupiopfx(int type)
{
    (void)type;
    snddrvfxchanges++;
}

// Sets the SPU memory limit from the reverb mode's work area, as the PS2 did, so the memory left for sounds is the same.
void SNDDRV_reverbmode(unsigned int setting, int delay, int feedback)
{
    (void)delay;
    (void)feedback;
    if (setting <= FXTYPE_CUSTOM) {
        setting = 0;
    } else if (setting == FXTYPE_ROOM) {
        setting = 1;
    } else if (setting == FXTYPE_STUDIOA) {
        setting = 2;
    } else if (setting == FXTYPE_STUDIOB) {
        setting = 3;
    } else if (setting == FXTYPE_STUDIOC) {
        setting = 4;
    } else if (setting == FXTYPE_HALL) {
        setting = 5;
    } else if (setting == FXTYPE_SPACE) {
        setting = 6;
    } else if (setting == FXTYPE_PIPE) {
        setting = 9;
    } else if (setting == FXTYPE_DELAY) {
        setting = 8;
    } else if (setting == FXTYPE_ECHO) {
        setting = 7;
    }
    if (setting > 9) {
        setting = 0; // the PS2 read past its table
    }
    SndDrvPs2.memlimitreverb = (SPU_MEMSIZE - sndreverbmemsize[setting]) >> 6;
}

void SNDDRV_initfx(int flags, int type)
{
    SNDFXBUS* bus = sndgs.fxbus;
    SNDFXCONFIG* config;

    SNDSYS_entercritical();
    if (flags & FXFLAG_SPU) {
        SNDDRV_reverbmode(type, bus->param1, bus->param2);
    }
    if (flags & FXFLAG_IOPCPU) {
        SNDDRV_setupiopfx(type);
    }
    if (flags & FXFLAG_MAINCPU) {
        if (type == FXTYPE_NONE) {
            sndmix.fxclear = 0;
            sndmix.fxsend = 0;
            sndmix.fxadd = 0;
            MIX_restorereverb();
        } else {
            if (type == FXTYPE_CUSTOM) {
                config = ps2_ptr_cast<SNDFXCONFIG*>(bus->param1);
            } else {
                config = ps2_ptr_cast<SNDFXCONFIG*>(snddrvdefaultfx);
            }
            MIX_initreverb(sndgs.sso.set.outputrate, config);
            sndmix.fxclear = MIXI_clearfx;
            sndmix.fxsend = MIXI_fxsend;
            sndmix.fxadd = MIXI_fxadd;
        }
    }
    SNDSYS_leavecritical();
}

int SNDDRV_resetfx(int flags)
{
    int bus = flags & ~FXFLAG_ALL;

    SndDrvPs2.fxflags[bus] = flags;
    SndDrvPs2.initfx = SNDDRV_initfx;
    if (sndgs.installed) {
        SNDDRV_initfx(flags, sndgs.fxbus[bus].type);
    }
    return 0;
}

// The SPU's effect bus level: no hardware reverb natively.
int SNDDRV_setfxbuslevel(int bus, int level)
{
    (void)bus;
    (void)level;
    return 0;
}

// Starts the platform: the segment table, the effects, the software mixer, then the sound thread. Returns 0.
int SNDPLATFORM_init()
{
    MIXCONFIG mix;
    int i;

    SNDSYS_entercritical();
    SndDrvPs2.psegments = static_cast<SNDDRVSEGMENT*>(SNDMEMI_allocz(sndgs.sso.set.maxbanks * sizeof(SNDDRVSEGMENT)));
    SndDrvPs2.numsegments = 0;
    if (sndgs.sso.set.outputrate == 24000) {
        SndDrvPs2.framesamples = 256;
    } else if (sndgs.sso.set.outputrate == 36000) {
        SndDrvPs2.framesamples = 384;
    } else {
        SndDrvPs2.framesamples = 512;
    }
    memset(gDrv.spukeyed, 0, sizeof(gDrv.spukeyed));
    memset(gDrv.iopkeyed, 0, sizeof(gDrv.iopkeyed));
    port_sound::voices_reset();
    SndDrvPs2.memlimitlow = SPU_FIRSTUNIT;
    SndDrvPs2.memlimithigh = SPU_UNITS;
    SndDrvPs2.memlimitreverb = SPU_UNITS;
    SNDSYS_leavecritical();

    SNDDRV_initfx((signed char)(SndDrvPs2.fxflags[0] | FXFLAG_SPU), sndgs.fxbus[0].type);
    for (i = 0; i < sndgs.sso.set.numrendermodes; i++) {
        if (sndgs.sso.set.rendermode[i] & RENDERMODE_MAINCPU) {
            mix.numoutputs = sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe;
            mix.numvoices = sndgs.sso.set.voicesmaincpu;
            mix.outputrate = sndgs.sso.set.outputrate;
            mix.voicestopped = SNDDRV_freegroupvoice;
            mix.Unknown6 = 0;
            MIX_create(&mix);
            gDrv.mixcreated = true;
            break;
        }
    }
    gDrv.initialised = 1;
    snddrvbound = 1;
    port_sound::output_start(sndgs.sso.set.outputrate, SndDrvPs2.framesamples, sound_frame);
    return 0;
}

// Shuts the platform down: lets the server run 10 more ticks, stops the sound thread, then frees what
// SNDPLATFORM_init allocated. Returns 0.
int SNDPLATFORM_restore()
{
    while (sndgs.incritical) {
        SNDSYS_leavecritical();
    }
    if (SndDrvPs2.initfx != 0) {
        SndDrvPs2.initfx(FXFLAG_SPU | FXFLAG_MAINCPU, FXTYPE_NONE);
    }
    unsigned int end = sndgs.audiotick + 10;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (sndgs.audiotick < end && port_sound::output_running() && std::chrono::steady_clock::now() < deadline) {
        SNDSYS_service();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        port::check_leaving();
    }
    SNDSYS_entercritical();
    gDrv.initialised = 0;
    SNDSYS_leavecritical();
    port_sound::output_stop();
    MIX_setfxdest(0);
    sndgs.installed = 0;
    SNDSYS_entercritical();
    port_sound::voices_reset();
    if (gDrv.mixcreated) {
        MIX_destroy();
        gDrv.mixcreated = false;
    }
    if (SndDrvPs2.psegments != 0) {
        SNDMEMI_free(SndDrvPs2.psegments);
        SndDrvPs2.psegments = 0;
    }
    SNDSYS_leavecritical();
    return 0;
}

// The game thread's interrupt-time service: nothing to do (as on the PS2).
void iSNDserve()
{
}

// --- voices ---------------------------------------------------------------------------------------------------

int SNDPLATFORM_stop(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (chan->rendermode & RENDERMODE_SPU) {
        for (i = 0; i < chan->numchan; i++) {
            int voice = chan->voices[i];
            if (voice >= 0 && voice < sndgs.sso.set.voicesspu) {
                gDrv.spukeyed[voice] = false;
                port_sound::spu_keyoff(voice);
            }
            SNDVOICEI_free(voice);
        }
    } else if (chan->rendermode & RENDERMODE_IOPCPU) {
        for (i = 0; i < chan->numchan; i++) {
            int index = chan->voices[i] - sndgs.sso.set.voicesspu;
            if (index >= 0 && index < sndgs.sso.set.voicesiopcpu) {
                gDrv.iopkeyed[index] = false;
                port_sound::iop_keyoff(index);
            }
            SNDVOICEI_free(chan->voices[i]);
        }
    } else {
        for (i = 0; i < chan->numchan; i++) {
            MIX_stop(chan->voices[i] - VOICES_BEFORE_MIXER);
            SNDVOICEI_free(chan->voices[i]);
        }
    }
    return 0;
}

int SNDPLATFORM_setpitch(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    unsigned long long pitch;
    int i;

    if (chan->rendermode & RENDERMODE_SPU) {
        pitch = (unsigned long long)((chan->samplerate << 12) / 48000) * chan->finalpitch >> 12;
        if (pitch >= 0x4000) {
            pitch = 0x3FFF; // the most the SPU takes
        }
        for (i = 0; i < chan->numchan; i++) {
            port_sound::spu_setpitch(chan->voices[i], (unsigned int)pitch);
        }
    } else if (chan->rendermode & RENDERMODE_IOPCPU) {
        int rate = sndgs.sso.set.outputrateiopcpu;
        pitch = (unsigned long long)((chan->samplerate << 12) / rate) * chan->finalpitch >> 12;
        for (i = 0; i < chan->numchan; i++) {
            port_sound::iop_setpitch(chan->voices[i] - sndgs.sso.set.voicesspu, (unsigned int)pitch, rate);
        }
    } else {
        pitch = ((unsigned long long)chan->samplerate << 16) / sndgs.sso.set.outputrate * chan->finalpitch >> 12;
        for (i = 0; i < chan->numchan; i++) {
            MIX_setpitch(chan->voices[i] - VOICES_BEFORE_MIXER, (int)pitch);
        }
    }
    return 0;
}

// The effect sends: no hardware or IOP reverb natively, so only the mixer's voices get theirs.
int SNDPLATFORM_setfxlevel(int key, int bus)
{
    CHANPUB* chan = &sndgs.chan[key];
    (void)bus;

    if (chan->rendermode & (RENDERMODE_SPU | RENDERMODE_IOPCPU)) {
        return 0;
    }
    for (int i = 0; i < chan->numchan; i++) {
        MIX_setfxlevel(chan->voices[i] - VOICES_BEFORE_MIXER, chan->maincpufxlevel[0] << 8);
    }
    return 0;
}

// A channel's volume and speaker gains, as the PS2 put them in the voice table: the gain (32767 = 1) times finalvol
// (0 to 127), shifted to 127 for full.
void SNDPLATFORM_setvol(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    int i;
    int j;

    if (chan->rendermode & RENDERMODE_SPU) {
        for (i = 0; i < chan->numchan; i++) {
            int voice = chan->voices[i];
            const short* balances = SndDrvPs2.voice[voice].balances;
            port_sound::spu_setvol(voice, gain(balances[1] * chan->finalvol >> 15),
                                   gain(balances[0] * chan->finalvol >> 15));
        }
    } else if (chan->rendermode & RENDERMODE_IOPCPU) {
        int outputs = sndgs.sso.set.outputchannels == 1 ? 2 : sndgs.sso.set.outputchannels;
        for (i = 0; i < chan->numchan; i++) {
            float gains[6] = {};
            for (j = 0; j < outputs && j < 6; j++) {
                gains[j] = gain(SndDrvPs2.voice[chan->voices[i]].balances[j] * chan->finalvol >> 15);
            }
            float left;
            float right;
            to_stereo(gains, &left, &right);
            port_sound::iop_setvol(chan->voices[i] - sndgs.sso.set.voicesspu, left, right);
        }
    } else {
        for (i = 0; i < chan->numchan; i++) {
            MIX_setvol(chan->voices[i] - VOICES_BEFORE_MIXER, chan->finalvol << 8,
                       SndDrvPs2.voice[chan->voices[i]].balances);
        }
    }
}

int SNDPLATFORM_timemult(int key, int timemult)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_MAINCPU) {
        for (int i = 0; i < chan->numchan; i++) {
            MIX_settimemult(chan->voices[i] - VOICES_BEFORE_MIXER, timemult);
        }
    }
    return 0;
}

void SNDDRV_setcliplevel(int key, int level)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_MAINCPU) {
        for (int i = 0; i < chan->numchan; i++) {
            MIX_setclip(chan->voices[i] - VOICES_BEFORE_MIXER, level);
        }
    }
}

void SNDPLATFORM_lowpass(int key, int cutoff)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_MAINCPU) {
        float ratio = cutoff * (1.0f / (sndgs.sso.set.outputrate * 0.5f));
        for (int i = 0; i < chan->numchan; i++) {
            MIX_setlowpass(chan->voices[i] - VOICES_BEFORE_MIXER, ratio);
        }
    }
}

void SNDPLATFORM_highpass(int key, int cutoff)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_MAINCPU) {
        for (int i = 0; i < chan->numchan; i++) {
            MIX_sethighpass(chan->voices[i] - VOICES_BEFORE_MIXER, cutoff);
        }
    }
}

int SNDPLATFORM_filteradd(int key, SNDFILTERDEF* filter)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_MAINCPU) {
        for (int i = 0; i < chan->numchan; i++) {
            MIX_filteradd(chan->voices[i] - VOICES_BEFORE_MIXER, i, filter);
        }
        return 0;
    }
    return -7;
}

int SNDPLATFORM_filterremove(int key, int order)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_MAINCPU) {
        for (int i = 0; i < chan->numchan; i++) {
            MIX_filterremove(chan->voices[i] - VOICES_BEFORE_MIXER, order);
        }
    }
    return 0;
}

// As snddrv.cpp.
void SNDDRV_mirrorgains(int angle, short* x, short* y, int dx, int dy)
{
    int deltaRegion;
    int pointRegion;
    int flipAxis;

    if (dx < 0 && dy < 0) {
        deltaRegion = dx < dy ? 1 : 2;
    } else if (dx >= 0 && dy >= 0) {
        deltaRegion = dx < dy ? 2 : 1;
    } else {
        int ax = dx > -1 ? dx : -dx;
        if (dy < 0 ? -dy < ax : dy < ax) {
            deltaRegion = 4;
        } else {
            deltaRegion = 3;
        }
    }
    flipAxis = 0;
    if ((unsigned int)(angle - AZIMUTH(90)) < AZIMUTH(180)) {
        pointRegion = 4;
        if (*x < *y) {
            pointRegion = 3;
        }
        if (deltaRegion < 3) {
            flipAxis = (pointRegion == 3 && deltaRegion == 2) ? 1 : 2;
        }
    } else {
        pointRegion = 1;
        if (*x < *y) {
            pointRegion = 2;
        }
        if (deltaRegion >= 3) {
            flipAxis = (pointRegion == 2 && deltaRegion == 3) ? 1 : 2;
        }
    }
    if (dx < 0) {
        *x *= -1;
    }
    if (dy < 0) {
        *y *= -1;
    }
    if (flipAxis == 1) {
        *x *= -1;
    } else if (flipAxis == 2) {
        *y *= -1;
    }
}

// As snddrv.cpp: the speaker gains of a channel's voices from its direction, then the volume.
void SNDPLATFORM_set3dpos(int key)
{
    short rear[6];
    CHANPUB* chan = &sndgs.chan[key];
    SNDDRVVOICE* gains = &SndDrvPs2.voice[key];
    SNDDRVSOURCE* layout = sndspkrlayout0;
    int i;
    int j;

    if (sndgs.sso.set.outputchannels == 1) {
        for (i = 0; i < chan->numchan; i++) {
            SndDrvPs2.voice[chan->voices[i]].balances[0] = 0x6000; // 0.75
            SndDrvPs2.voice[chan->voices[i]].balances[1] = 0x6000;
        }
        if (chan->numchan == 6) {
            SndDrvPs2.voice[chan->voices[5]].balances[0] = 0;
            SndDrvPs2.voice[chan->voices[5]].balances[1] = 0;
        }
        SNDPLATFORM_setvol(key);
        return;
    }

    if (chan->numchan == 1) {
        if (sndgs.sso.set.outputlfe) {
            gains->balances[sndgs.sso.set.outputchannels] = 0;
        }
        SNDI_aztospkrvol(chan->azimuth, gains->balances);
        if (chan->rendermode & RENDERMODE_SURROUND) {
            SNDDRV_mirrorgains(chan->azimuth, &gains->balances[1], gains->balances, gains->lastleft, gains->lastright);
            gains->lastleft = gains->balances[1];
            gains->lastright = gains->balances[0];
        } else if (sndgs.sso.set.outputchannels == 5 && (chan->rendermode & RENDERMODE_SPU)) {
            SNDI_aztospkrvol((unsigned short)(chan->azimuth - AZIMUTH(180)), rear);
            gains->balances[4] = rear[2];
            gains->balances[1] = rear[3];
        }
    } else {
        if (sndgs.sso.set.outputchannels == 2) {
            if (chan->rendermode & RENDERMODE_SURROUND) {
                if (chan->numchan == 6) {
                    layout = sndspkrlayout3swapped;
                } else if (chan->numchan == 4) {
                    layout = sndspkrlayout5swapped;
                }
            } else if (chan->numchan == 6) {
                layout = sndspkrlayout3;
            } else if (chan->numchan == 4) {
                layout = sndspkrlayout5;
            }
        }
        for (i = 0; i < chan->numchan; i++) {
            if (i == 5 && sndgs.sso.set.outputlfe) {
                for (j = 0; j < sndgs.sso.set.outputchannels; j++) {
                    SndDrvPs2.voice[chan->voices[i]].balances[j] = 0;
                }
                SndDrvPs2.voice[chan->voices[i]].balances[j] = 32767;
            } else {
                SNDI_aztospkrvol(chan->azimuthOffsets[i] + layout[i].azimuth, SndDrvPs2.voice[chan->voices[i]].balances);
            }
            for (j = 0; j < sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe; j++) {
                SndDrvPs2.voice[chan->voices[i]].balances[j] =
                    SndDrvPs2.voice[chan->voices[i]].balances[j] * layout[i].level >> 15;
            }
            if ((chan->rendermode & RENDERMODE_SURROUND) &&
                (unsigned int)(chan->azimuthOffsets[i] + layout[i].azimuth - (AZIMUTH(90) + 1)) < AZIMUTH(180) - 1) {
                SndDrvPs2.voice[chan->voices[i]].balances[0] *= -1;
            }
        }
    }
    SNDPLATFORM_setvol(key);
}

int SNDPLATFORM_asyncresolvetimbre(SNDIPATCHHEADER* patch, char* mem, int* start)
{
    if (*start == 0) {
        *start = patch->sampleoffset[0];
    }
    *patch->paudioramaddr = (int)(intptr_t)mem + (patch->sampleoffset[0] - *start);
    return 0;
}

// Starts a timbre's voices on a channel through its render path (SPU, IOP CPU or the mixer). Returns 0.
int SNDPLATFORM_playtimbre(SNDIPATCHHEADER* patch, void* bank, int voice, int timemult, int pad2, int lowpasscutoff,
                           int highpasscutoff)
{
    CHANPUB* chan = &sndgs.chan[voice];
    int i;

    if (chan->rendermode & RENDERMODE_SPU) {
        SNDPLATFORM_setpitch(voice);
        SNDPLATFORM_set3dpos(voice);
        SNDPLATFORM_setfxlevel(voice, 0);
        for (i = 0; i < chan->numchan; i++) {
            int v = chan->voices[i];
            int address = *patch->paudioramaddr;
            if (i == 1) {
                address += (chan->frames << 4) / 28; // a stereo sample's second channel follows the first
            }
            SndDrvPs2.voice[v].addr = address;
            if (v >= 0 && v < sndgs.sso.set.voicesspu) {
                gDrv.spukeyed[v] = true;
                port_sound::spu_keyon(v, address);
            }
        }
    } else if (chan->rendermode & RENDERMODE_IOPCPU) {
        SNDPLATFORM_setpitch(voice);
        SNDPLATFORM_set3dpos(voice);
        SNDPLATFORM_setfxlevel(voice, 0);
        for (i = 0; i < chan->numchan; i++) {
            int v = chan->voices[i];
            int index = v - sndgs.sso.set.voicesspu;
            int address = *patch->paudioramaddr + (patch->sampleoffset[i] - patch->sampleoffset[0]);
            SndDrvPs2.voice[v].addr = address;
            if (index >= 0 && index < sndgs.sso.set.voicesiopcpu) {
                gDrv.iopkeyed[index] = true;
                port_sound::iop_keyon(index, address);
            }
        }
    } else {
        for (i = 0; i < chan->numchan; i++) {
            MIX_playinit(chan->voices[i] - VOICES_BEFORE_MIXER, patch->samplerep, 1,
                         static_cast<char*>(bank) + patch->sampleoffset[i], 0, chan->numchan, chan->frames,
                         patch->sustainstart, patch->sustainend, i);
        }
        SNDPLATFORM_setpitch(chan->voices[0]);
        SNDPLATFORM_set3dpos(chan->voices[0]);
        SNDPLATFORM_setfxlevel(chan->voices[0], 0);
        SNDPLATFORM_timemult(chan->voices[0], timemult);
        SNDDRV_setcliplevel(chan->voices[0], pad2);
        SNDPLATFORM_lowpass(chan->voices[0], lowpasscutoff);
        SNDPLATFORM_highpass(chan->voices[0], highpasscutoff);
        for (i = 0; i < chan->numchan; i++) {
            MIX_play(chan->voices[i] - VOICES_BEFORE_MIXER);
        }
    }
    return 0;
}

// The frame a voice has reached: SPU voices from the address of the block they play (28 frames per 16 bytes), IOP
// voices their frame (-1 once ended), the mixer's from the mixer.
int SNDPLATFORM_getcurframe(int key)
{
    CHANPUB* chan = &sndgs.chan[key];

    if (chan->rendermode & RENDERMODE_SPU) {
        return (unsigned int)((port_sound::spu_curaddr(key) - SndDrvPs2.voice[key].addr) * 28) >> 4;
    }
    if (chan->rendermode & RENDERMODE_IOPCPU) {
        int index = key - sndgs.sso.set.voicesspu;
        return port_sound::iop_playing(index) ? port_sound::iop_curframe(index) : -1;
    }
    return MIX_getframe(key - VOICES_BEFORE_MIXER);
}

// --- sound memory ---------------------------------------------------------------------------------------------

// Copies to sound memory (RENDERMODE_IOPCPU: the IOP's, else the SPU's) at once and returns the transfer's id.
int SNDPLATFORM_download(int type, void* src, void* dst, int size)
{
    if (size > 0) {
        int address = (int)(intptr_t)dst;
        if (type == RENDERMODE_IOPCPU) {
            port_sound::iop_write(address, src, size);
        } else {
            port_sound::spu_write(address, src, size);
        }
    }
    if (++gDrv.transferid == 0) {
        gDrv.transferid = 1;
    }
    return gDrv.transferid;
}

int SNDPLATFORM_downloadcomplete(int id)
{
    (void)id;
    return 1;
}

// The queued transfers of the PS2 go at once natively (SNDbankadd and the streams use these).
int SNDDRV_queuedownload(int type, int src, int dst, int size, int priority)
{
    (void)priority;
    return SNDPLATFORM_download(type, ps2_ptr_cast<void*>(src), ps2_ptr_cast<void*>(dst), size);
}

int SNDDRV_queuetransfer(int type, int src, int dst, int size, int priority)
{
    return SNDDRV_queuedownload(type, src, dst, size, priority);
}

int SNDDRV_waittransfer(int id)
{
    (void)id;
    return 1;
}

// Room left in the transfer queue: never full natively.
int SNDDRV_transferspace(void)
{
    return MAXTRANSFERS;
}

void SNDDRV_kicktransfers(int inInterrupt)
{
    (void)inInterrupt;
}

void SNDDRV_clipsegment(int* start, int* count)
{
    if (*start < SndDrvPs2.memlimitlow) {
        int clipped = SndDrvPs2.memlimitlow - *start;
        *start = SndDrvPs2.memlimitlow;
        *count -= clipped;
    }
    if (*start + *count > SndDrvPs2.memlimithigh) {
        *count = SndDrvPs2.memlimithigh - *start;
    }
    if (*start + *count > SndDrvPs2.memlimitreverb) {
        *count = SndDrvPs2.memlimitreverb - *start;
    }
}

// As snddrv.cpp: IOP memory for RENDERMODE_IOPCPU, else the first gap of the sorted segment table that holds the size
// in 64-byte units. Returns the address, or 0 when nothing fits.
void* SNDPLATFORM_memalloc(int type, int size)
{
    int start;
    int length;
    int i = 0;
    int j;
    SNDDRVSEGMENT* segment;
    SNDDRVSEGMENT* previous;

    if (type == RENDERMODE_IOPCPU) {
        return (void*)(intptr_t)port_sound::iop_alloc(size + 64);
    }
    if (SndDrvPs2.psegments == 0 || SndDrvPs2.numsegments >= sndgs.sso.set.maxbanks) {
        return 0;
    }
    size += 63;
    size >>= 6;
    if (SndDrvPs2.numsegments == 0) {
        start = SndDrvPs2.memlimitlow;
        length = SndDrvPs2.memlimithigh - SndDrvPs2.memlimitlow;
        SNDDRV_clipsegment(&start, &length);
        if (length < size) {
            return 0;
        }
    } else {
        for (i = 0; i < SndDrvPs2.numsegments; i++) {
            segment = &SndDrvPs2.psegments[i];
            if (i == 0) {
                start = SndDrvPs2.memlimitlow;
            } else {
                previous = &SndDrvPs2.psegments[i - 1];
                start = previous->start + previous->size;
            }
            length = segment->start - start;
            SNDDRV_clipsegment(&start, &length);
            if (length >= size) {
                for (j = SndDrvPs2.numsegments; i < j; j--) {
                    SndDrvPs2.psegments[j] = SndDrvPs2.psegments[j - 1];
                }
                goto insert;
            }
        }
        previous = &SndDrvPs2.psegments[i - 1];
        start = previous->start + previous->size;
        length = SndDrvPs2.memlimithigh - start;
        SNDDRV_clipsegment(&start, &length);
        if (length < size) {
            return 0;
        }
    }
insert:
    segment = &SndDrvPs2.psegments[i];
    segment->start = start;
    segment->size = size;
    SndDrvPs2.numsegments++;
    return (void*)(intptr_t)(start << 6);
}

int SNDPLATFORM_memfree(int type, void* mem)
{
    if (type == RENDERMODE_IOPCPU) {
        return port_sound::iop_free((int)(intptr_t)mem);
    }
    unsigned int address = (unsigned int)(uintptr_t)mem >> 6;
    for (int i = 0; i < SndDrvPs2.numsegments; i++) {
        if (SndDrvPs2.psegments[i].start == address) {
            SndDrvPs2.numsegments--;
            for (; i < SndDrvPs2.numsegments; i++) {
                SndDrvPs2.psegments[i] = SndDrvPs2.psegments[i + 1];
            }
            return 0;
        }
    }
    return SNDERR_BADPARAM;
}

int SNDPLATFORM_memlimits(int low, int high)
{
    if (low == -1) {
        SndDrvPs2.memlimitlow = SPU_FIRSTUNIT;
    } else {
        low = (low + 63) >> 6;
        if (low < SPU_FIRSTUNIT) {
            return SNDERR_BADPARAM;
        }
        SndDrvPs2.memlimitlow = low;
    }
    if (high == -1) {
        SndDrvPs2.memlimithigh = SPU_UNITS;
    } else {
        high = (high + 63) >> 6;
        if (high > SPU_UNITS) {
            return SNDERR_BADPARAM;
        }
        SndDrvPs2.memlimithigh = high;
    }
    return 0;
}

int SNDDRV_memlargest(int* out)
{
    int start;
    int length;
    int best = 0;
    int i;
    SNDDRVSEGMENT* segment;
    SNDDRVSEGMENT* previous;

    if (SndDrvPs2.numsegments == 0 || SndDrvPs2.psegments == 0) {
        start = SndDrvPs2.memlimitlow;
        length = SndDrvPs2.memlimithigh - SndDrvPs2.memlimitlow;
        SNDDRV_clipsegment(&start, &length);
        best = length;
        *out = start;
    } else {
        for (i = 0; i < SndDrvPs2.numsegments; i++) {
            segment = &SndDrvPs2.psegments[i];
            if (i == 0) {
                start = segment->start;
                length = segment->start - SPU_FIRSTUNIT;
            } else {
                previous = &SndDrvPs2.psegments[i - 1];
                start = previous->start + previous->size;
                length = segment->start - start;
            }
            SNDDRV_clipsegment(&start, &length);
            if (best < length) {
                best = length;
                *out = start;
            }
        }
        previous = &SndDrvPs2.psegments[i - 1];
        start = previous->start + previous->size;
        length = SndDrvPs2.memlimitreverb - start;
        SNDDRV_clipsegment(&start, &length);
        if (best < length) {
            best = length;
            *out = start;
        }
    }
    *out <<= 6;
    return best << 6;
}

// --- the library mutex ----------------------------------------------------------------------------------------

void SNDI_mutexalloc()
{
    std::lock_guard<std::mutex> lock(gMutex.m);
    gMutex.sem = 1;
    gMutex.owner = std::thread::id();
    gMutex.count = 0;
}

// The PS2 deleted the semaphore; the native one stays usable.
void SNDI_mutexfree() {}

void SNDI_mutexlock()
{
    std::thread::id self = std::this_thread::get_id();
    std::unique_lock<std::mutex> lock(gMutex.m);
    if (gMutex.owner == self) {
        gMutex.count++;
        return;
    }
    port::wait_or_leave(gMutex.cv, lock, [] { return gMutex.sem > 0; });
    gMutex.sem--;
    gMutex.owner = self;
    gMutex.count++;
}

// As on the PS2, an unlock by a thread that doesn't hold it only signals when nobody does.
void SNDI_mutexunlock()
{
    std::thread::id self = std::this_thread::get_id();
    std::lock_guard<std::mutex> lock(gMutex.m);
    if (gMutex.owner == self) {
        gMutex.count--;
        if (gMutex.count == 0) {
            gMutex.owner = std::thread::id();
        }
    }
    if (gMutex.count <= 0) {
        if (gMutex.sem < 1) {
            gMutex.sem++;
        }
        gMutex.cv.notify_one();
    }
}
