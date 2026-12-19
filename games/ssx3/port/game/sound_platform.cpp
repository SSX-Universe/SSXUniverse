// EA's sound library platform layer (SNDPLATFORM_* / SNDDRV_*), native: the counterpart of game/src/snd/ps2/
// snddrv.cpp, which is left out of the build (port/excluded_units.cmake). See sound_native.h for the whole picture.
//
// What stays as it was: every function's contract with the library (the voice numbering - SPU voices first, then
// the IOP CPU voices, then the software mixer's, each kind's range from SNDPLATFORM_getvoicerange -, the return
// values, how a channel's pitch, volume, panning and dry level reach its voices, when ended voices are freed) and
// the sound memory bookkeeping: SNDPLATFORM_memalloc/memfree/memlimits and SNDDRV_memlargest keep the PS2's segment
// table of "SPU RAM" in 64-byte units with the same limits (0x141 units reserved at the bottom, 2 MB less the reverb
// work area at the top), so cPS2SoundManager's own accounting of that memory still adds up. The memory is real now:
// sound_voices.cpp holds 2 MB of sound RAM and the IOP sound memory, and the downloads copy into them at once.
//
// What changes: no IOP, SIF RPC, DMA, VU0 or scratchpad state; the SPU and IOP voices are played by the port's own
// mixer (sound_voices.cpp) and the software mixer's output goes to the platform (sound_output.cpp). Deviations, all
// for the lack of the hardware: at most 2 output channels (the PC / Quest output is stereo; no DTS encoder, so
// S/PDIF mode 2 is treated as mode 1), the main CPU effect is never routed to the IOP, and SNDPLATFORM_outputlatency
// reports the real buffering between the mixer and the speakers (the PS2 returned 0) for the movie player's A/V sync.
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include "common.h"
#include "snd.h"
#include <string.h>

#include "../core/threads.h"
#include "sound_native.h"

// The sound library's global state (snddrv.cpp defined it on the PS2).
SNDGLOBALSTATE sndgs;

namespace {

// What SndDrvPs2 kept that the native layer still needs (the field names of SNDPLATFORMSTATE in the comments).
struct NativeDriver {
    unsigned short numsegments; // Unknown1A98: SPU memory segments in use
    unsigned short memlow;      // Unknown1A9A: the lowest SPU memory limit, in 64-byte units
    unsigned short memhigh;     // Unknown1A9C: the upper limit SNDPLATFORM_memlimits sets
    unsigned short memreverb;   // Unknown1A9E: where the reverb work area starts
    SNDDRVSEGMENT* segments;    // Unknown1AA0: the SPU memory segments, in address order
    int vblank;                 // Unknown1AA8: >= 0 when the variable timer counts vertical blanks
    signed char initialised;    // Unknown1AAD
    short blockframes;          // Unknown1AB0: samples per sound frame
    int transferid;             // Unknown0CBC: the last download id
    // The voice table's effect settings (SNDVOICETABLE 0x010-0x016), kept though no hardware effect plays them.
    unsigned char reverbmode;
    unsigned char reverbdepth[2];
    short fxpair[2];
    uint64_t wetmask; // SNDVOICETABLE 0x000: the SPU voices' effect sends
    uint64_t drymask; // SNDVOICETABLE 0x008: the SPU voices' dry outputs
    bool spukeyed[port_sound::kSpuVoices]; // the SPU voices the library has keyed on (Unknown020[].Unknown0 != 0)
    bool iopkeyed[port_sound::kIopVoices]; // the IOP voices likewise (Unknown1A0[].Unknown0 != 0)
    bool mixcreated;
    bool voicetable; // SndDrvPs2.Unknown0CB0 != 0: set by the first SNDPLATFORM_init, never cleared
    double vblankms; // time towards the next vertical blank
};
NativeDriver gDrv;

// Each voice's speaker gains (D_0050BB98, SndDrvPs2.UnknownE8C.Unknown0C on the PS2).
SNDDRVVOICE gVoiceGains[0x60];

// The software mixer's output, one buffer of 16-bit samples per output channel.
short gMixOut[6][0x200];

// The reverb memory each mode takes.
const int kReverbMemSize[10] = { 16, 0x226C0, 0x21F40, 0x24840, 0x26FE0, 0x2ADE0, 0x2F6C0, 0x38040, 0x38040, 0x23C00 };

// Pairs of 16-bit gains, 256 angles (the Dolby Pro Logic matrix panning of rendermode 0x40).
const short kAngleGains[512] = {
    0x5A82, 0x5A82, 0x5C13, 0x58EA, 0x5E5F, 0x5679, 0x609A, 0x53F9,
    0x62C4, 0x516B, 0x64DD, 0x4ECD, 0x6639, 0x4D08, 0x6834, 0x4A54,
    0x6A1D, 0x4793, 0x6BF4, 0x44C6, 0x6DB7, 0x41EC, 0x6F67, 0x3F07,
    0x707D, 0x3D13, 0x720C, 0x3A1C, 0x7387, 0x371A, 0x74EF, 0x340F,
    0x7641, 0x30FB, 0x7717, 0x2EE9, 0x7847, 0x2BC7, 0x7962, 0x289D,
    0x7A68, 0x256C, 0x7B58, 0x2234, 0x7C32, 0x1EF7, 0x7CB8, 0x1CCB,
    0x7D6E, 0x1984, 0x7E0E, 0x163A, 0x7E98, 0x12EB, 0x7F0B, 0x0F99,
    0x7F4C, 0x0D61, 0x7F9A, 0x0A0A, 0x7FD3, 0x06B2, 0x7FF4, 0x0359,
    0x7FFF, 0x0000, 0x7FFE, 0x011D, 0x7FFE, 0x011D, 0x7FF4, 0x0359,
    0x7FEC, 0x0477, 0x7FEC, 0x0477, 0x7FE0, 0x0595, 0x7FC2, 0x07D0,
    0x7FC2, 0x07D0, 0x7FB0, 0x08ED, 0x7F83, 0x0B27, 0x7F83, 0x0B27,
    0x7F69, 0x0C44, 0x7F4C, 0x0D61, 0x7F4C, 0x0D61, 0x7F0B, 0x0F99,
    0x7EE7, 0x10B5, 0x7EE7, 0x10B5, 0x7E98, 0x12EB, 0x7E98, 0x12EB,
    0x7E6C, 0x1406, 0x7E3E, 0x1520, 0x7E3E, 0x1520, 0x7DDB, 0x1753,
    0x7DA5, 0x186C, 0x7DA5, 0x186C, 0x7D33, 0x1A9C, 0x7CF7, 0x1BB4,
    0x7CF7, 0x1BB4, 0x7C76, 0x1DE1, 0x7C32, 0x1EF7, 0x7C32, 0x1EF7,
    0x7BEC, 0x200C, 0x7B58, 0x2234, 0x7B58, 0x2234, 0x7B0A, 0x2348,
    0x7A68, 0x256C, 0x7A68, 0x256C, 0x7A13, 0x267D, 0x79BC, 0x278D,
    0x79BC, 0x278D, 0x7906, 0x29AC, 0x78A8, 0x2ABA, 0x78A8, 0x2ABA,
    0x77E4, 0x2CD3, 0x777F, 0x2DDF, 0x777F, 0x2DDF, 0x7717, 0x2EE9,
    0x7641, 0x30FB, 0x7641, 0x30FB, 0x75D3, 0x3203, 0x75D3, 0x3203,
    0x74EF, 0x340F, 0x7479, 0x3514, 0x7479, 0x3514, 0x7387, 0x371A,
    0x730B, 0x381C, 0x730B, 0x381C, 0x728D, 0x391D, 0x7189, 0x3B1A,
    0x7189, 0x3B1A, 0x7104, 0x3C17, 0x6FF3, 0x3E0E, 0x6FF3, 0x3E0E,
    0x6F67, 0x3F07, 0x6ED9, 0x4000, 0x6ED9, 0x4000, 0x6DB7, 0x41EC,
    0x6D23, 0x42E1, 0x6D23, 0x42E1, 0x6BF4, 0x44C6, 0x6B59, 0x45B6,
    0x6ABC, 0x46A5, 0x6ABC, 0x46A5, 0x697C, 0x4880, 0x68D9, 0x496A,
    0x68D9, 0x496A, 0x678D, 0x4B3C, 0x66E4, 0x4C23, 0x66E4, 0x4C23,
    0x6639, 0x4D08, 0x64DD, 0x4ECD, 0x64DD, 0x4ECD, 0x642C, 0x4FAE,
    0x62C4, 0x516B, 0x62C4, 0x516B, 0x620D, 0x5246, 0x609A, 0x53F9,
    0x5FDD, 0x54D0, 0x5FDD, 0x54D0, 0x5F1F, 0x55A6, 0x5D9C, 0x574B,
    0x5D9C, 0x574B, 0x5CD9, 0x581C, 0x5B4B, 0x59B7, 0x5B4B, 0x59B7,
    0x5A82, 0x5A82, 0x59B7, 0x5B4B, 0x59B7, 0x5B4B, 0x581C, 0x5CD9,
    0x574B, 0x5D9C, 0x574B, 0x5D9C, 0x55A6, 0x5F1F, 0x54D0, 0x5FDD,
    0x53F9, 0x609A, 0x53F9, 0x609A, 0x5246, 0x620D, 0x516B, 0x62C4,
    0x516B, 0x62C4, 0x4FAE, 0x642C, 0x4ECD, 0x64DD, 0x4ECD, 0x64DD,
    0x4D08, 0x6639, 0x4C23, 0x66E4, 0x4C23, 0x66E4, 0x4B3C, 0x678D,
    0x496A, 0x68D9, 0x496A, 0x68D9, 0x4880, 0x697C, 0x46A5, 0x6ABC,
    0x45B6, 0x6B59, 0x45B6, 0x6B59, 0x44C6, 0x6BF4, 0x42E1, 0x6D23,
    0x42E1, 0x6D23, 0x41EC, 0x6DB7, 0x4000, 0x6ED9, 0x4000, 0x6ED9,
    0x3F07, 0x6F67, 0x3E0E, 0x6FF3, 0x3E0E, 0x6FF3, 0x3C17, 0x7104,
    0x3B1A, 0x7189, 0x3B1A, 0x7189, 0x391D, 0x728D, 0x381C, 0x730B,
    0x381C, 0x730B, 0x371A, 0x7387, 0x3514, 0x7479, 0x3514, 0x7479,
    0x340F, 0x74EF, 0x3203, 0x75D3, 0x3203, 0x75D3, 0x30FB, 0x7641,
    0x2EE9, 0x7717, 0x2EE9, 0x7717, 0x2DDF, 0x777F, 0x2DDF, 0x777F,
    0x2CD3, 0x77E4, 0x2ABA, 0x78A8, 0x2ABA, 0x78A8, 0x29AC, 0x7906,
    0x278D, 0x79BC, 0x278D, 0x79BC, 0x267D, 0x7A13, 0x256C, 0x7A68,
    0x256C, 0x7A68, 0x2348, 0x7B0A, 0x2234, 0x7B58, 0x2234, 0x7B58,
    0x200C, 0x7BEC, 0x1EF7, 0x7C32, 0x1EF7, 0x7C32, 0x1DE1, 0x7C76,
    0x1BB4, 0x7CF7, 0x1BB4, 0x7CF7, 0x1A9C, 0x7D33, 0x186C, 0x7DA5,
    0x186C, 0x7DA5, 0x1753, 0x7DDB, 0x1520, 0x7E3E, 0x1520, 0x7E3E,
    0x1406, 0x7E6C, 0x12EB, 0x7E98, 0x12EB, 0x7E98, 0x10B5, 0x7EE7,
    0x0F99, 0x7F0B, 0x0F99, 0x7F0B, 0x0D61, 0x7F4C, 0x0D61, 0x7F4C,
    0x0C44, 0x7F69, 0x0B27, 0x7F83, 0x0B27, 0x7F83, 0x08ED, 0x7FB0,
    0x07D0, 0x7FC2, 0x07D0, 0x7FC2, 0x0595, 0x7FE0, 0x0477, 0x7FEC,
    0x0477, 0x7FEC, 0x0359, 0x7FF4, 0x011D, 0x7FFE, 0x011D, 0x7FFE,
    0x0000, 0x7FFF, 0x0359, 0x7FF4, 0x06B2, 0x7FD3, 0x0A0A, 0x7F9A,
    0x0D61, 0x7F4C, 0x0F99, 0x7F0B, 0x12EB, 0x7E98, 0x163A, 0x7E0E,
    0x1984, 0x7D6E, 0x1CCB, 0x7CB8, 0x1EF7, 0x7C32, 0x2234, 0x7B58,
    0x256C, 0x7A68, 0x289D, 0x7962, 0x2BC7, 0x7847, 0x2EE9, 0x7717,
    0x330A, 0x7562, 0x3618, 0x7401, 0x381C, 0x730B, 0x3B1A, 0x7189,
    0x3E0E, 0x6FF3, 0x40F7, 0x6E49, 0x43D4, 0x6C8C, 0x46A5, 0x6ABC,
    0x4880, 0x697C, 0x4B3C, 0x678D, 0x4DEB, 0x658C, 0x508D, 0x6379,
    0x5321, 0x6154, 0x54D0, 0x5FDD, 0x574B, 0x5D9C, 0x59B7, 0x5B4B,
};

// The speaker direction and level of each input channel, for each way of laying them out (sndgs + 0x238).
struct tSndSource {
    unsigned short azimuth;
    short level;
};
static_assert(sizeof(tSndSource) == 4, "tSndSource");
tSndSource (*layouts())[6]
{
    return reinterpret_cast<tSndSource(*)[6]>(sndgs.Unknown238);
}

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

int spu_count()
{
    return sndgs.sso.set.voicesspu;
}

int mixer_base()
{
    return sndgs.sso.set.voicesspu + sndgs.sso.set.voicesiopcpu;
}

float clamp_gain(float v)
{
    return std::min(1.0f, std::max(-1.0f, v));
}

// The output channels as left and right. The library numbers the speakers clockwise from the front: with two,
// channel 0 is the one at azimuth 0x4000 (the right; pan 127 and a stereo sample's second channel go there) and
// channel 1 the one at 0xC000 (the left). The SPU path wrote channel 1's gain into the voice's first (left) volume.
void to_stereo(const float* channels, float* left, float* right)
{
    if (sndgs.sso.set.outputchannels <= 1) {
        *left = *right = channels[0];
    } else {
        *left = channels[1];
        *right = channels[0];
    }
}

// Frees the voices whose sound has ended (SNDDRV_freeendedvoices): an SPU or IOP channel's master voice that has
// stopped takes all of its channel's voices with it.
void free_ended_voices()
{
    int i;
    int j;
    int spu = spu_count();
    for (i = 0; i < spu && i < port_sound::kSpuVoices; i++) {
        if (gDrv.spukeyed[i] && sndgs.chan[i].masterchan == -1 && !port_sound::spu_playing(i)) {
            for (j = 0; j < sndgs.chan[i].numchan; j++) {
                int voice = sndgs.chan[i].voices[j];
                if (voice >= 0 && voice < port_sound::kSpuVoices) {
                    gDrv.spukeyed[voice] = false;
                    port_sound::spu_keyoff(voice);
                }
                SNDVOICEI_free(voice);
            }
        }
    }
    for (i = 0; i < sndgs.sso.set.voicesiopcpu && i < port_sound::kIopVoices; i++) {
        CHANPUB* chan = &sndgs.chan[i + spu];
        if (gDrv.iopkeyed[i] && chan->masterchan == -1 && !port_sound::iop_playing(i)) {
            for (j = 0; j < chan->numchan; j++) {
                int voice = chan->voices[j];
                int index = voice - spu;
                if (index >= 0 && index < port_sound::kIopVoices) {
                    gDrv.iopkeyed[index] = false;
                    port_sound::iop_keyoff(index);
                }
                SNDVOICEI_free(voice);
            }
        }
    }
}

// One sound frame: what the PS2's sound thread did each time the IOP asked for the next buffer (SNDDRV_thread).
// Runs on the sound thread (sound_output.cpp).
void sound_frame(float* left, float* right, int frames)
{
    int i;
    gMutexLockFn();
    if (!gDrv.initialised) {
        // Shut down (the PS2's thread checked SndDrvPs2.Unknown1AAD the same way): silence.
        gMutexUnlockFn();
        return;
    }
    if (sndgs.profileenter != 0) {
        sndgs.profileenter();
    }
    SNDSYSI_timerservice(94);
    // The variable timer counts vertical blanks (the PS2's VBlank handler), or sound frames when the game asked for
    // an update period.
    if (gDrv.vblank < 0) {
        sndgs.variabletimertick++;
    } else if (sndgs.variabletimerincr > 0.0f) {
        gDrv.vblankms += frames * 1000.0 / sndgs.sso.set.outputrate;
        while (gDrv.vblankms >= sndgs.variabletimerincr) {
            gDrv.vblankms -= sndgs.variabletimerincr;
            sndgs.variabletimertick++;
        }
    }
    SNDSYSI_variabletimerservice();
    free_ended_voices();
    int channels = gDrv.mixcreated ? sndmix.mc.Unknown5 : 0;
    if (gDrv.mixcreated) {
        void* outputs[6];
        for (i = 0; i < 6; i++) {
            outputs[i] = gMixOut[i];
        }
        MIX_audio(outputs, frames);
    }
    SNDPKTPLAYI_flushcallbackdata();
    if (sndgs.profileleave != 0) {
        sndgs.profileleave();
    }
    port_sound::voices_mix(left, right, frames, sndgs.sso.set.outputrate);
    gMutexUnlockFn();

    if (gDrv.mixcreated) {
        // The mixer's buses, as it was created (the channel count can change while it runs).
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

// Frees a software mixer voice, given by its mixer index (the mixer's voice-done callback).
void SNDDRV_freegroupvoice(void* voice)
{
    int index = (int)(intptr_t)voice;
    index += sndgs.sso.set.voicesspu;
    index += sndgs.sso.set.voicesiopcpu;
    SNDVOICEI_free(index);
}

// Gives the first voice and the end of the voice range for a rendermode bit: 8, 0x100 or 4.
void SNDPLATFORM_getvoicerange(int rendermode, int* first, int* end)
{
    if (rendermode & 0x8) {
        *first = 0;
        *end = sndgs.sso.set.voicesspu;
    } else if (rendermode & 0x100) {
        *first = sndgs.sso.set.voicesspu;
        *end = sndgs.sso.set.voicesspu + sndgs.sso.set.voicesiopcpu;
    } else if (rendermode & 0x4) {
        *first = sndgs.sso.set.voicesspu + sndgs.sso.set.voicesiopcpu;
        *end = sndgs.voicestotal;
    }
}

// Fills in the output capabilities and the default set-up values (48 SPU voices, 3 render modes, a 48 kHz output).
// Native: at most 2 output channels. Returns 0.
int SNDPLATFORM_outputcaps()
{
    static char modulepath[] = "host0:";
    SNDSYSCAP* cap = reinterpret_cast<SNDSYSCAP*>(sndgs.sso.cap);
    cap->numrendermodes = 0;
    cap->outputratemin = 24000;
    cap->voicesmaincpumax = 0x20;
    cap->outputratemax = 48000;
    cap->voicesiopcpumax = 0x10;
    cap->outputchannelsmax = 2;
    cap->outputchannelsmin = 1;
    sndgs.sso.set.outputspdifmode = 1;
    cap->voicesspumax = 0x30;
    cap->rendermode[0] = 40;
    cap->numrendermodes = 6;
    sndgs.sso.set.useeax = 0;
    sndgs.sso.set.voicesmaincpu = 8;
    cap->rendermode[3] = 72;
    cap->rendermode[1] = 36;
    cap->rendermode[4] = 68;
    cap->rendermode[2] = 288;
    sndgs.sso.set.voicesiopcpu = 8;
    sndgs.sso.set.rendermode[0] = 40;
    sndgs.sso.set.rendermode[1] = 36;
    sndgs.sso.set.outputrate = 48000;
    cap->rendermode[5] = 320;
    sndgs.sso.set.numrendermodes = 3;
    sndgs.sso.set.rendermode[2] = 288;
    sndgs.sso.set.voicesspu = 0x30;
    sndgs.sso.set.maxstreams = 8;
    sndgs.sso.set.outputrateiopcpu = 48000;
    sndgs.sso.set.outputchannels = 2;
    sndgs.sso.set.routemaincpufxtoiopcpu = 0;
    sndgs.sso.set.resamplequality = 25;
    sndgs.sso.set.loadiopmodules = 1;
    sndgs.sso.set.iopmodulepath = modulepath;
    sndgs.sso.set.iopcpuresamplequality = 25;
    sndgs.sso.set.virtualspkrcfg3d[0][0] = 0;
    sndgs.sso.set.virtualspkrcfg3d[1][0] = 0x4000;
    sndgs.sso.set.virtualspkrcfg3d[1][1] = 0xC000;
    sndgs.sso.set.virtualspkrcfg3d[2][0] = 10922;
    sndgs.sso.set.virtualspkrcfg3d[2][1] = 0x8000;
    sndgs.sso.set.virtualspkrcfg3d[2][2] = 54613;
    sndgs.sso.set.virtualspkrcfg3d[3][0] = 0x2000;
    sndgs.sso.set.virtualspkrcfg3d[3][1] = 0x6000;
    sndgs.sso.set.virtualspkrcfg3d[3][2] = 40960;
    sndgs.sso.set.virtualspkrcfg3d[3][3] = 0xE000;
    sndgs.sso.set.virtualspkrcfg3d[4][0] = 0;
    sndgs.sso.set.virtualspkrcfg3d[4][1] = 0x2000;
    sndgs.sso.set.virtualspkrcfg3d[4][2] = 0x6000;
    sndgs.sso.set.virtualspkrcfg3d[4][3] = 40960;
    sndgs.sso.set.virtualspkrcfg3d[4][4] = 0xE000;
    return 0;
}

// Applies the output settings in sndgs.sso.set: clamps them to what the output can do, then (when the sound system
// is installed) moves the channels to the new channel count, or (before that) keeps them as they are. Native: no
// DTS (S/PDIF mode bit 2 is dropped) and no routing of the main CPU effect to the IOP. Returns 0.
int SNDPLATFORM_outputset()
{
    SNDSYSSET set = sndgs.sso.set;
    set.outputspdifmode &= ~2;
    if (set.outputspdifmode == 0) {
        set.outputspdifmode = 1;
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
    if (set.outputspdifmode & 1) {
        if (set.outputchannels >= 3) {
            set.outputchannels = 2;
        }
        set.outputlfe = 0;
    }
    if (set.dtsquality > 100) {
        set.dtsquality = 100;
    }
    SNDSYSCAP* cap = reinterpret_cast<SNDSYSCAP*>(sndgs.sso.cap);
    if (set.outputchannels < cap->outputchannelsmin) {
        set.outputchannels = cap->outputchannelsmin;
    } else if (cap->outputchannelsmax < set.outputchannels) {
        set.outputchannels = cap->outputchannelsmax;
    }
    if (set.outputchannels == 5) {
        set.outputlfe = 1;
    } else {
        set.outputlfe = 0;
    }
    if (cap->voicesmaincpumax < set.voicesmaincpu) {
        set.voicesmaincpu = cap->voicesmaincpumax;
    }
    if (set.voicesiopcpu > cap->voicesiopcpumax) {
        set.voicesiopcpu = cap->voicesiopcpumax;
    }
    if (cap->voicesspumax < set.voicesspu) {
        set.voicesspu = cap->voicesspumax;
    }
    if (set.maxstreams > 0x20) {
        set.maxstreams = 0x20;
    }
    MIX_setresamplequality(set.resamplequality);
    if (sndgs.sso.set.fastramaddr && ((uintptr_t)set.fastramaddr & 0xF)) {
        set.fastramaddr = reinterpret_cast<void*>(((uintptr_t)set.fastramaddr + 0xF) & ~(uintptr_t)0xF);
        set.fastramsize -= 0x10;
    }
    if (sndgs.installed) {
        sndgs.sso.set.resamplequality = set.resamplequality;
        sndgs.sso.set.iopcpuresamplequality = set.iopcpuresamplequality;
        if (sndgs.prevset.outputchannels != set.outputchannels) {
            sndgs.sso.set.outputchannels = set.outputchannels;
            for (int i = 0; i < sndgs.voicestotal; i++) {
                CHANPUB* channel = &sndgs.chan[i];
                if (channel->status == 1 && channel->masterchan < 0) {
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

// Maps a reverb setting (0, 5, 10, 20, 30, 40, 50, 100, 110 or 120) to a mode number, then sets the SPU memory
// limit from that mode's work area and keeps the reverb settings (no hardware reverb plays them).
void SNDDRV_reverbmode(unsigned int setting)
{
    if (setting < 2) {
        setting = 0;
    } else if (setting == 5) {
        setting = 1;
    } else if (setting == 10) {
        setting = 2;
    } else if (setting == 20) {
        setting = 3;
    } else if (setting == 30) {
        setting = 4;
    } else if (setting == 40) {
        setting = 5;
    } else if (setting == 50) {
        setting = 6;
    } else if (setting == 100) {
        setting = 9;
    } else if (setting == 110) {
        setting = 8;
    } else if (setting == 120) {
        setting = 7;
    }
    if (setting > 9) {
        setting = 0; // the PS2 indexed past its table
    }
    gDrv.memreverb = (0x200000 - kReverbMemSize[setting]) >> 6;
    gDrv.reverbmode = setting;
    gDrv.reverbdepth[0] = sndgs.fxbus2[0].Unknown04.Byte;
    gDrv.reverbdepth[1] = sndgs.fxbus2[0].Unknown08.Byte;
}

// The IOP effect (bus 1): nothing to set up natively. With routemaincpufxtoiopcpu (never set natively) the PS2 also
// sent the main CPU effect to the IOP.
void SNDDRV_setupiopfx(int busType)
{
    (void)busType;
}

// Applies the sound platform setting for one rendermode bit (8, 0x100 or 4), inside the critical section.
void SNDDRV_initfx(int rendermode)
{
    SNDSYS_entercritical();
    if (rendermode == 0x8) {
        SNDDRV_reverbmode(sndgs.fxbus2[0].Unknown00);
    } else if (rendermode == 0x100) {
        SNDDRV_setupiopfx(sndgs.fxbus1[0].Unknown00);
    } else if (rendermode == 0x4) {
        if (sndgs.fxbus0[0].Unknown00 != 1 || sndgs.sso.set.routemaincpufxtoiopcpu != 0) {
            if (sndgs.sso.set.routemaincpufxtoiopcpu == 0) {
                sndmix.fxadd = 0;
            }
            MIX_restorereverb();
        } else {
            MIX_initreverb(sndgs.sso.set.outputrate,
                           ps2_ptr_cast<unsigned char*>(sndgs.fxbus0[0].Unknown04.Word));
        }
    }
    SNDSYS_leavecritical();
}

// Applies the platform setting for a rendermode bit again (see SNDDRV_initfx). Returns 0.
int SNDDRV_resetfx(int unused, int rendermode)
{
    (void)unused;
    SNDDRV_initfx(rendermode);
    return 0;
}

// With the 8 bit of the flags set, keeps bus 2's two levels (times 32767), as the PS2 put them in the voice table.
void SNDDRV_setfxpair(int unknown, int flags)
{
    (void)unknown;
    if (gDrv.voicetable && (flags & 0x8)) {
        gDrv.fxpair[0] = (short)(int)(sndgs.fxbus2[0].Pair.Unknown00 * 32767.0f);
        gDrv.fxpair[1] = (short)(int)(sndgs.fxbus2[0].Pair.Unknown04 * 32767.0f);
    }
}

// Starts the sound platform: the per-bank segment table, the frame length, the effects, the software mixer, the
// timer, then the sound thread and the audio output. Returns 0.
int SNDPLATFORM_init()
{
    int i;
    struct MIXCONFIG mix;

    SNDSYS_entercritical();
    gDrv.segments = static_cast<SNDDRVSEGMENT*>(SNDMEMI_allocz(sndgs.sso.set.maxbanks * 4));
    gDrv.numsegments = 0;
    int rate = sndgs.sso.set.outputrate;
    if (rate == 24000) {
        gDrv.blockframes = 0x100;
    } else if (rate == 36000) {
        gDrv.blockframes = 0x180;
    } else {
        gDrv.blockframes = 0x200;
    }
    gDrv.drymask = 0xFFFFFFFFFFFFULL;
    gDrv.wetmask = 0;
    for (i = 0; i < port_sound::kSpuVoices; i++) {
        gDrv.spukeyed[i] = false;
    }
    for (i = 0; i < port_sound::kIopVoices; i++) {
        gDrv.iopkeyed[i] = false;
    }
    port_sound::voices_reset();
    gDrv.voicetable = true;
    SNDDRV_setfxpair(0, 8);
    gDrv.memlow = 321;
    gDrv.memhigh = 0x8000;
    SNDSYS_leavecritical();

    SNDDRV_initfx(8);
    SNDDRV_initfx(4);
    for (i = 0; i < sndgs.sso.set.numrendermodes; i++) {
        if (sndgs.sso.set.rendermode[i] & 4) {
            mix.Unknown5 = sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe;
            mix.Unknown4 = sndgs.sso.set.voicesmaincpu;
            mix.Unknown0 = sndgs.sso.set.outputrate;
            mix.Unknown8 = SNDDRV_freegroupvoice;
            mix.Unknown6 = 0;
            MIX_create(&mix);
            gDrv.mixcreated = true;
            break;
        }
    }
    if (sndgs.sso.set.updateperiod == -1.0f) {
        sndgs.variabletimerincr = 16.683349609375f; // NTSC vertical blanks
        gDrv.vblank = 0;
    } else {
        sndgs.variabletimerincr = 10.666667f;
        gDrv.vblank = -1;
    }
    gDrv.vblankms = 0.0;
    gDrv.initialised = 1;
    SNDI_defaultspeakers();
    port_sound::output_start(rate, gDrv.blockframes, sound_frame);
    return 0;
}

// Shuts the sound platform down: leaves the critical section, lets the server run 10 more ticks, stops the sound
// thread, then frees what SNDPLATFORM_init allocated. Returns 0.
int SNDPLATFORM_restore()
{
    while ((unsigned char)sndgs.incritical) {
        SNDSYS_leavecritical();
    }
    unsigned int end = sndgs.audiotick + 10;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(1);
    while (sndgs.audiotick < end && port_sound::output_running() && std::chrono::steady_clock::now() < deadline) {
        SNDSYS_service();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        port::check_leaving();
    }
    // Off under the lock, so no sound frame runs from here on (one already running finishes first), then the thread
    // is stopped (without waiting long: see output_stop).
    SNDSYS_entercritical();
    gDrv.initialised = 0;
    SNDSYS_leavecritical();
    port_sound::output_stop();
    MIX_setfxdest(0);
    SNDSYS_entercritical();
    port_sound::voices_reset();
    if (gDrv.mixcreated) {
        MIX_destroy();
        gDrv.mixcreated = false;
    }
    if (gDrv.segments) {
        SNDMEMI_free(gDrv.segments);
        gDrv.segments = 0;
    }
    SNDSYS_leavecritical();
    return 0;
}

// --- voices ---------------------------------------------------------------------------------------------------

int SNDPLATFORM_stop(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (chan->rendermode & 0x8) {
        for (i = 0; i < chan->numchan; i++) {
            int voice = chan->voices[i];
            if (voice >= 0 && voice < port_sound::kSpuVoices) {
                gDrv.spukeyed[voice] = false;
                port_sound::spu_keyoff(voice);
            }
            SNDVOICEI_free(voice);
        }
    } else if (chan->rendermode & 0x100) {
        for (i = 0; i < chan->numchan; i++) {
            int index = chan->voices[i] - sndgs.sso.set.voicesspu;
            if (index >= 0 && index < port_sound::kIopVoices) {
                gDrv.iopkeyed[index] = false;
                port_sound::iop_keyoff(index);
            }
            SNDVOICEI_free(chan->voices[i]);
        }
    } else {
        for (i = 0; i < chan->numchan; i++) {
            MIX_stop(chan->voices[i] - mixer_base());
            SNDVOICEI_free(chan->voices[i]);
        }
    }
    return 0;
}

// The voice pitch is samplerate scaled to the output rate (4096 = 1.0), times finalpitch. SPU voices (at 48000 Hz,
// clamped to 0x3FFF) and IOP voices (at outputrateiopcpu) go to the native voices; the rest (at outputrate) go
// through MIX_setpitch.
int SNDPLATFORM_setpitch(int key)
{
    CHANPUB* chan = &sndgs.chan[key];
    unsigned int pitch;
    int i;

    if (chan->rendermode & 8) {
        pitch = (unsigned int)((chan->samplerate << 12) / 48000 * chan->finalpitch) >> 12;
        if (pitch >= 0x4000) {
            pitch = 0x3FFF;
        }
        for (i = 0; i < chan->numchan; i++) {
            port_sound::spu_setpitch(chan->voices[i], pitch);
        }
    } else if (chan->rendermode & 0x100) {
        int iopRate = sndgs.sso.set.outputrateiopcpu;
        pitch = (unsigned int)((chan->samplerate << 12) / iopRate * chan->finalpitch) >> 12;
        for (i = 0; i < chan->numchan; i++) {
            port_sound::iop_setpitch(chan->voices[i] - sndgs.sso.set.voicesspu, pitch, iopRate);
        }
    } else {
        pitch = (unsigned int)((chan->samplerate << 12) / sndgs.sso.set.outputrate * chan->finalpitch) >> 8;
        for (i = 0; i < chan->numchan; i++) {
            MIX_setpitch(chan->voices[i] - mixer_base(), pitch);
        }
    }
    return 0;
}

// Applies the level SNDI_calcfxlevel worked out for an fx bus to each of the channel's voices. SPU voices only had
// the send switched on or off, IOP voices got a level in the voice table: neither is heard natively (no hardware or
// IOP effect). The software mixer's voices get it as a 0 to 1 level.
int SNDPLATFORM_setfxlevel(int key, int bus)
{
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (chan->rendermode & 8) {
        for (i = 0; i < chan->numchan; i++) {
            int voice = chan->voices[i];
            if (voice < 0 || voice >= 64) continue;
            if (chan->Unknown62[0] != 0) {
                gDrv.wetmask |= 1ULL << voice;
            } else {
                gDrv.wetmask &= ~(1ULL << voice);
            }
        }
    } else if (chan->rendermode & 0x100) {
        // The IOP effect send level (finalvol * level scaled to 127): no IOP effect natively.
    } else {
        float level = chan->finalvol * chan->Unknown62[bus] / 32767.0f;
        for (i = 0; i < chan->numchan; i++) {
            SNDMIX_setwetgain(chan->voices[i] - mixer_base(), bus, level);
        }
    }
    return 0;
}

// Applies a channel's volume and speaker gains to each of its voices.
void SNDPLATFORM_setvol(int key)
{
    CHANPUB* ch = &sndgs.chan[key];
    float sc;
    int i;
    int j;
    int outputCount = sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe;

    if (ch->rendermode & 8) {
        // The SPU voice's two volumes: speaker 1 and speaker 0 (left and right), times finalvol.
        for (i = 0; i < ch->numchan; i++) {
            int voice = ch->voices[i];
            const float* balances = gVoiceGains[voice].balances;
            port_sound::spu_setvol(voice, clamp_gain(balances[1] * ch->finalvol), clamp_gain(balances[0] * ch->finalvol));
        }
    } else if (ch->rendermode & 0x100) {
        sc = ch->finalvol * (float)ch->drylevel * 0.0078740157186985016f;
        for (i = 0; i < ch->numchan; i++) {
            float gains[6] = {};
            for (j = 0; j < outputCount && j < 6; j++) {
                gains[j] = clamp_gain(sc * gVoiceGains[ch->voices[i]].balances[j]);
            }
            float left, right;
            to_stereo(gains, &left, &right);
            port_sound::iop_setvol(ch->voices[i] - sndgs.sso.set.voicesspu, left, right);
        }
    } else {
        sc = ch->finalvol * (float)ch->drylevel * 0.0078740157186985016f;
        for (i = 0; i < ch->numchan; i++) {
            for (j = 0; j < outputCount; j++) {
                SNDMIX_setdrygain(ch->voices[i] - mixer_base(), j, sc * gVoiceGains[ch->voices[i]].balances[j]);
            }
        }
    }
}

// Applies a channel's dry level to its voices: SPU voices have their dry output switched on or off by whether the
// dry level is non-zero; the other kinds fold the dry level into the volume, so they recompute it.
void SNDPLATFORM_setdrylevel(int idx)
{
    CHANPUB* channel = &sndgs.chan[idx];
    int i;
    if (channel->rendermode & 8) {
        for (i = 0; i < channel->numchan; i++) {
            int voice = channel->voices[i];
            if (voice < 0 || voice >= 64) continue;
            if (channel->drylevel) {
                gDrv.drymask |= 1ULL << voice;
            } else {
                gDrv.drymask &= ~(1ULL << voice);
            }
            port_sound::spu_setdry(voice, channel->drylevel != 0);
        }
    } else {
        SNDPLATFORM_setvol(idx);
    }
}

int SNDPLATFORM_timemult(int key, int timemult)
{
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (chan->rendermode & 4) {
        for (i = 0; i < chan->numchan; i++) {
            MIX_settimemult(chan->voices[i] - mixer_base(), timemult);
        }
    }
    return 0;
}

// Sets the clip level of a channel's software-mixer voices (render bit 4 only).
void SNDDRV_setcliplevel(int channelIndex, int amount)
{
    CHANPUB* channel = &sndgs.chan[channelIndex];
    int i;
    if (channel->rendermode & 4) {
        for (i = 0; i < channel->numchan; i++) {
            MIX_setclip(channel->voices[i] - mixer_base(), amount);
        }
    }
}

// Sets the low-pass cutoff of each of a channel's software-mixer voices, as a fraction of half the output rate.
void SNDPLATFORM_lowpass(int key, int cutoff)
{
    CHANPUB* chan = &sndgs.chan[key];
    int i;

    if (chan->rendermode & 4) {
        float ratio = cutoff * (1.0f / (sndgs.sso.set.outputrate * 0.5f));
        for (i = 0; i < chan->numchan; i++) {
            MIX_setlowpass(chan->voices[i] - mixer_base(), ratio);
        }
    }
}

// Sets the high-pass cutoff of a channel's software-mixer voices (render bit 4 only).
void SNDPLATFORM_highpass(int channelIndex, int cutoff)
{
    CHANPUB* channel = &sndgs.chan[channelIndex];
    int i;
    if (channel->rendermode & 4) {
        for (i = 0; i < channel->numchan; i++) {
            MIX_sethighpass(channel->voices[i] - mixer_base(), cutoff);
        }
    }
}

// Adds a custom filter to each of a channel's software-mixer voices; -7 for other render kinds.
int SNDPLATFORM_filteradd(int index, SNDFILTERDEF* filter)
{
    CHANPUB* entry = &sndgs.chan[index];
    if (entry->rendermode & 4) {
        for (int i = 0; i < entry->numchan; i++) {
            MIX_filteradd(entry->voices[i] - mixer_base(), i, (SNDFILTERDEF*)filter);
        }
        return 0;
    }
    return -7;
}

// Removes a custom filter from each of a channel's software-mixer voices. Returns 0.
int SNDPLATFORM_filterremove(int index, int order)
{
    CHANPUB* entry = &sndgs.chan[index];
    if (entry->rendermode & 4) {
        for (int i = 0; i < entry->numchan; i++) {
            MIX_filterremove(entry->voices[i] - mixer_base(), order);
        }
    }
    return 0;
}

// --- panning --------------------------------------------------------------------------------------------------

// Looks up the pair of gains for an angle (the top bits of a 32-bit angle pick it) as floats in -1 to 1.
void SNDDRV_azimuthgains(unsigned int angle, float* out)
{
    const short* in = kAngleGains + ((angle >> 6) & 0x3FC) / 2;
    for (int i = 1; i >= 0; i--) {
        *out++ = (float)*in++ / 32767.0f;
    }
}

// Mirrors a pair of speaker gains into the quadrant of a direction: classifies the direction (dx, dy) into one of
// four regions by its signs and which component is larger, and the gains into another by the azimuth (front or rear
// half) and which gain is larger; negates x for a negative dx and y for a negative dy, then one more axis when the two
// regions disagree.
void SNDDRV_mirrorgains(int ang, float* x, float* y, int dx, int dy)
{
    int deltaRegion, flipAxis, pointRegion;
    if (dx < 0 && dy < 0) {
        deltaRegion = dx < dy ? 1 : 2;
    } else if (dx >= 0 && dy >= 0) {
        deltaRegion = dx < dy ? 2 : 1;
    } else {
        int ax = dx > -1 ? dx : -dx;
        if (dy < 0 ? -dy < ax : dy < ax)
            deltaRegion = 4;
        else
            deltaRegion = 3;
    }
    flipAxis = 0;
    if ((unsigned)(ang - 0x4000) < 0x8000) {
        pointRegion = 4;
        if (*x < *y)
            pointRegion = 3;
        if (deltaRegion < 3)
            flipAxis = (pointRegion == 3 && deltaRegion == 2) ? 1 : 2;
    } else {
        pointRegion = 1;
        if (*x < *y)
            pointRegion = 2;
        if (deltaRegion >= 3)
            flipAxis = (pointRegion == 2 && deltaRegion == 3) ? 1 : 2;
    }
    if (dx < 0)
        *x = -*x;
    if (dy < 0)
        *y = -*y;
    if (flipAxis == 1)
        *x = -*x;
    else if (flipAxis == 2)
        *y = -*y;
}

// Works out the speaker gains of a channel's voices from its direction, then applies the volume.
void SNDPLATFORM_set3dpos(int key)
{
    CHANPUB* ch = &sndgs.chan[key];
    SNDDRVVOICE* gains = &gVoiceGains[key];
    tSndSource (*layout_table)[6] = layouts();
    float rear[8];
    int i;
    int j;
    int layout = 0;

    if (sndgs.sso.set.outputchannels == 1) {
        for (i = 0; i < ch->numchan; i++) {
            int voice = ch->voices[i];
            gVoiceGains[voice].balances[1] = 0.7071068f;
            gVoiceGains[voice].balances[0] = 0.7071068f;
        }
        if (ch->numchan == 6) {
            gVoiceGains[ch->voices[5]].balances[0] = 0.0f;
            gVoiceGains[ch->voices[5]].balances[1] = 0.0f;
        }
        SNDPLATFORM_setvol(key);
        return;
    }

    if (ch->numchan == 1) {
        if (sndgs.sso.set.outputlfe) {
            gains->balances[sndgs.sso.set.outputchannels] = 0.0f;
        }
        if (ch->rendermode & 0x40) {
            SNDDRV_azimuthgains(ch->azimuth, gains->balances);
            SNDDRV_mirrorgains(ch->azimuth, &gains->balances[1], &gains->balances[0], gains->Unknown1C, gains->Unknown1E);
            gains->Unknown1C = (int)(gains->balances[1] * 32767.0f);
            gains->Unknown1E = (int)(gains->balances[0] * 32767.0f);
        } else {
            SNDI_aztospkrvol(ch->azimuth, gains->balances);
        }
        if (sndgs.sso.set.outputchannels == 5 && (ch->rendermode & 8)) {
            SNDI_aztospkrvol((unsigned short)(ch->azimuth - 0x8000), rear);
            gains->balances[4] = rear[2];
            gains->balances[1] = rear[3];
        }
    } else {
        if (sndgs.sso.set.outputchannels == 5 && !sndgs.sso.set.outputlfe) {
            if (ch->numchan == 6) {
                layout = 1;
            }
        } else if (sndgs.sso.set.outputchannels == 4) {
            if (ch->numchan == 5 || ch->numchan == 6) {
                layout = 2;
            }
        } else if (sndgs.sso.set.outputchannels == 2) {
            if (ch->rendermode & 0x40) {
                if (ch->numchan == 6) {
                    layout = 1;
                }
            } else if (ch->numchan == 5 || ch->numchan == 6) {
                layout = 3;
            } else if (ch->numchan == 4) {
                layout = 5;
            }
        }

        for (i = 0; i < ch->numchan; i++) {
            SNDDRVVOICE* voice = &gVoiceGains[ch->voices[i]];
            if (i == 5 && sndgs.sso.set.outputlfe) {
                for (j = 0; j < sndgs.sso.set.outputchannels; j++) {
                    voice->balances[j] = 0.0f;
                }
                voice->balances[j] = 1.0f;
            } else if (ch->rendermode & 0x40) {
                SNDDRV_azimuthgains((unsigned short)(ch->azimuthOffsets[i] + layout_table[layout][i].azimuth),
                                    voice->balances);
            } else {
                SNDI_aztospkrvol(ch->azimuthOffsets[i] + (short)layout_table[layout][i].azimuth, voice->balances);
                if (ch->numchan >= 5 && i == 1 && sndgs.sso.set.outputchannels == 5 && (ch->rendermode & 8)) {
                    SNDI_aztospkrvol(0x8000, rear);
                    gVoiceGains[ch->voices[1]].balances[4] = rear[2];
                    gVoiceGains[ch->voices[1]].balances[1] = rear[3];
                }
            }
            for (j = 0; j < sndgs.sso.set.outputchannels + sndgs.sso.set.outputlfe; j++) {
                voice->balances[j] = voice->balances[j] * layout_table[layout][i].level / 32767.0f;
            }
            if ((ch->rendermode & 0x40) &&
                (unsigned int)(ch->azimuthOffsets[i] + (short)layout_table[layout][i].azimuth - 0x4001) < 0x7FFF) {
                voice->balances[0] = -voice->balances[0];
            }
        }
    }
    SNDPLATFORM_setvol(key);
}

// --- playing --------------------------------------------------------------------------------------------------

// Points a patch's sound memory address at its sample once the bank's sample data is placed at mem; *start keeps
// the first sample offset seen. Returns 0.
int SNDPLATFORM_asyncresolvetimbre(SNDIPATCHHEADER* patch, char* mem, int* start)
{
    if (*start == 0) {
        *start = patch->sampleoffset[0];
    }
    *patch->paudioramaddr = (int)(intptr_t)mem + (patch->sampleoffset[0] - *start);
    return 0;
}

// Starts a timbre's voices on a channel through its render path (SPU, IOP CPU or the mixer).
int SNDPLATFORM_playtimbre(SNDIPATCHHEADER* patchHeader, void* bank, int key, int timeMult, int clip, int lowpass,
                           int highpass)
{
    CHANPUB* ch = &sndgs.chan[key];
    int i;
    char* base = (char*)bank;

    if (ch->rendermode & 8) {
        SNDPLATFORM_setpitch(key);
        SNDPLATFORM_set3dpos(key);
        SNDPLATFORM_setdrylevel(key);
        SNDPLATFORM_setfxlevel(key, 0);
        for (i = 0; i < ch->numchan; i++) {
            int voice = ch->voices[i];
            int address = *patchHeader->paudioramaddr + (patchHeader->sampleoffset[i] - patchHeader->sampleoffset[0]);
            gVoiceGains[voice].Unknown18 = address;
            if (voice >= 0 && voice < port_sound::kSpuVoices) {
                gDrv.spukeyed[voice] = true;
                port_sound::spu_keyon(voice, address);
            }
        }
    } else if (ch->rendermode & 0x100) {
        SNDPLATFORM_setpitch(key);
        SNDPLATFORM_set3dpos(key);
        SNDPLATFORM_setfxlevel(key, 0);
        for (i = 0; i < ch->numchan; i++) {
            int voice = ch->voices[i];
            int index = voice - sndgs.sso.set.voicesspu;
            int address = *patchHeader->paudioramaddr + (patchHeader->sampleoffset[i] - patchHeader->sampleoffset[0]);
            gVoiceGains[voice].Unknown18 = address;
            if (index >= 0 && index < port_sound::kIopVoices) {
                gDrv.iopkeyed[index] = true;
                port_sound::iop_keyon(index, address);
            }
        }
    } else {
        for (i = 0; i < ch->numchan; i++) {
            MIX_playinit(ch->voices[i] - mixer_base(), patchHeader->samplerep, 1, base + patchHeader->sampleoffset[i],
                         base + patchHeader->sampleoffset[0] + patchHeader->loopoffset[i],
                         patchHeader->ptimestretchdata[i], ch->numchan, ch->frames, patchHeader->sustainstart,
                         patchHeader->sustainend, 0, 0, (signed char)patchHeader->platformver, i);
        }
        SNDPLATFORM_setpitch(ch->voices[0]);
        SNDPLATFORM_set3dpos(ch->voices[0]);
        SNDPLATFORM_setfxlevel(ch->voices[0], 0);
        SNDPLATFORM_timemult(ch->voices[0], timeMult);
        SNDDRV_setcliplevel(ch->voices[0], clip);
        SNDPLATFORM_lowpass(ch->voices[0], lowpass);
        SNDPLATFORM_highpass(ch->voices[0], highpass);
        for (i = 0; i < ch->numchan; i++) {
            MIX_play(ch->voices[i] - mixer_base());
        }
    }
    return 0;
}

// The frame a voice has reached: SPU voices from the address of the block they play (28 frames per 16 bytes), IOP
// voices their frame (-1 once ended, as snddrv.irx reported it), the mixer's from the mixer.
int SNDPLATFORM_getcurframe(int key)
{
    CHANPUB* channel = &sndgs.chan[key];
    unsigned int mode = channel->rendermode;
    if (mode & 0x8) {
        return (unsigned int)((port_sound::spu_curaddr(key) - gVoiceGains[key].Unknown18) * 0x1C) >> 4;
    }
    if (mode & 0x100) {
        int index = key - sndgs.sso.set.voicesspu;
        return port_sound::iop_playing(index) ? port_sound::iop_curframe(index) : -1;
    }
    return MIX_getframe(key - mixer_base());
}

// --- sound memory ---------------------------------------------------------------------------------------------

// Copies size bytes to sound memory (8: sound RAM, 0x100: IOP memory) and returns the transfer's id. The copy is
// done at once, so SNDPLATFORM_downloadcomplete always says so.
int SNDPLATFORM_download(int type, void* src, void* dst, int size)
{
    if (size > 0) {
        int address = (int)(intptr_t)dst;
        if (type == 0x100) {
            port_sound::iop_write(address, src, size);
        } else {
            port_sound::spu_write(address, src, size);
        }
    }
    gDrv.transferid++;
    if (gDrv.transferid == 0) {
        gDrv.transferid = 1;
    }
    return gDrv.transferid;
}

int SNDPLATFORM_downloadcomplete(int id)
{
    (void)id;
    return 1;
}

// Clips a start and count to the SPU memory limits.
void SNDDRV_clipsegment(int* start, int* count)
{
    {
        int lowest = gDrv.memlow;
        int value = *start;
        if (value < lowest) {
            *start = lowest;
            *count -= lowest - value;
        }
    }
    if (gDrv.memhigh < *start + *count) {
        *count = gDrv.memhigh - *start;
    }
    if (gDrv.memreverb < *start + *count) {
        *count = gDrv.memreverb - *start;
    }
}

// Allocates sound memory: play location 0x100 takes size + 0x40 bytes of IOP memory; otherwise it finds the first gap
// of the sorted segment table, clipped by SNDDRV_clipsegment, that holds the size in 64-byte units, inserts the
// segment there and returns its byte address, or 0 when nothing fits.
char* SNDPLATFORM_memalloc(int type, int size)
{
    int start;
    int length;
    int i;
    int j;
    int gapStart;
    SNDDRVSEGMENT* segment;
    SNDDRVSEGMENT* prev;

    i = 0;
    if (type == 0x100) {
        return (char*)(intptr_t)port_sound::iop_alloc(size + 0x40);
    }
    if (gDrv.segments == 0 || gDrv.numsegments >= sndgs.sso.set.maxbanks) {
        return 0;
    }
    size += 0x3F;
    size >>= 6;
    if (gDrv.numsegments == 0) {
        start = gDrv.memlow;
        length = gDrv.memhigh - gDrv.memlow;
        SNDDRV_clipsegment(&start, &length);
        if (length < size) {
            return 0;
        }
    } else {
        for (i = 0; i < gDrv.numsegments; i++) {
            segment = &gDrv.segments[i];
            if (i == 0) {
                gapStart = gDrv.memlow;
            } else {
                prev = &gDrv.segments[i - 1];
                gapStart = prev->start;
                gapStart += prev->size;
            }
            start = gapStart;
            length = segment->start - gapStart;
            SNDDRV_clipsegment(&start, &length);
            if (length >= size) {
                for (j = gDrv.numsegments; i < j; j--) {
                    gDrv.segments[j] = gDrv.segments[j - 1];
                }
                goto insert;
            }
        }
        prev = &gDrv.segments[i - 1];
        start = prev->start + prev->size;
        length = gDrv.memhigh - start;
        SNDDRV_clipsegment(&start, &length);
        if (length >= size) {
            goto insert;
        }
        return 0;
    }
insert:
    segment = &gDrv.segments[i];
    segment->start = start;
    segment->size = size;
    gDrv.numsegments++;
    return (char*)(intptr_t)(start << 6);
}

// Frees sound memory: IOP memory for play location 0x100, else the SPU memory segment starting at the address.
// Returns 0, or -8 when no segment starts there.
int SNDPLATFORM_memfree(int type, void* mem)
{
    if (type == 0x100) {
        return port_sound::iop_free((int)(intptr_t)mem);
    }
    unsigned int address = (unsigned int)(uintptr_t)mem >> 6;
    for (int i = 0; i < gDrv.numsegments; i++) {
        if (gDrv.segments[i].start == address) {
            gDrv.numsegments--;
            for (; i < gDrv.numsegments; i++) {
                gDrv.segments[i] = gDrv.segments[i + 1];
            }
            return 0;
        }
    }
    return -8;
}

// Sets the SPU memory limits (64-byte units, so a size rounds up to 64): the lower one starts at 0x141 units
// (-1 picks that), the upper one is at most 0x8000 (-1 picks that). Returns 0, or -8 if one is out of range.
int SNDPLATFORM_memlimits(int low, int high)
{
    if (low == -1) {
        gDrv.memlow = 0x141;
    } else {
        low = (low + 0x3F) >> 6;
        if (low < 0x141) return -8;
        gDrv.memlow = low;
    }
    if (high == -1) {
        gDrv.memhigh = 0x8000;
    } else {
        high = (high + 0x3F) >> 6;
        if (high > 0x8000) return -8;
        gDrv.memhigh = high;
    }
    return 0;
}

// Finds the largest free block of SPU memory: checks the gaps before, between and after the allocated segments,
// stores the block's byte address in *out and returns its size in bytes. (As on the PS2, the first gap is measured
// from the first segment's start and the last one against the reverb limit.)
int SNDDRV_memlargest(int* out)
{
    int start;
    int length;
    int best = 0;
    int i;
    SNDDRVSEGMENT* seg;
    SNDDRVSEGMENT* prev;

    if (gDrv.numsegments == 0 || gDrv.segments == 0) {
        start = gDrv.memlow;
        length = gDrv.memhigh - gDrv.memlow;
        SNDDRV_clipsegment(&start, &length);
        best = length;
        *out = start;
    } else {
        for (i = 0; i < gDrv.numsegments; i++) {
            seg = &gDrv.segments[i];
            if (i == 0) {
                start = seg->start;
                length = seg->start - 321;
                SNDDRV_clipsegment(&start, &length);
                if (best < length) {
                    best = length;
                    *out = start;
                }
            } else {
                prev = &gDrv.segments[i - 1];
                start = prev->start + prev->size;
                length = seg->start - start;
                SNDDRV_clipsegment(&start, &length);
                if (best < length) {
                    best = length;
                    *out = start;
                }
            }
        }
        prev = &gDrv.segments[i - 1];
        start = prev->start + prev->size;
        length = gDrv.memreverb - start;
        SNDDRV_clipsegment(&start, &length);
        if (best < length) {
            best = length;
            *out = start;
        }
    }
    *out <<= 6;
    return best << 6;
}

// The output latency in ms: what is buffered between the mixer and the speakers (the PS2 returned 0).
int SNDPLATFORM_outputlatency(void)
{
    return port_sound::output_running() ? port_sound::output_latency_ms() : 0;
}

// --- the library mutex ----------------------------------------------------------------------------------------

// Creates the sound library's mutex, unowned.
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

// As on the PS2, an unlock by a thread that doesn't hold it only signals when nobody does (the count is 0); the
// native semaphore never counts above 1.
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
