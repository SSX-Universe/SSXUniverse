// SSX Tricky: SSX 3's port's (games/ssx3/port/game), whose sound library is the same but for a few calls.
// The native sound back end's internal interface (port/game/sound_*.cpp).
//
// On the PS2 EA's sound library had three kinds of voices: SPU2 hardware voices (rendermode 8, PS-ADPCM samples in
// the SPU2's 2 MB of sound RAM), IOP CPU voices (rendermode 0x100, mixed by snddrv.irx on the IOP from samples in IOP
// memory) and main CPU voices (rendermode 4, the library's own software mixer, MIX_*, which the port compiles as it
// is). snddrv.cpp drove the first two over SIF RPC and fed the third's output to the IOP. The port replaces it:
//   sound_platform.cpp  the SNDPLATFORM_* / SNDDRV_* layer, sndgs, the library mutex and the sound frame (what the
//                       PS2's sound thread did each time the IOP asked for more PCM);
//   sound_voices.cpp    "sound RAM" and "IOP sound memory" as ordinary memory, and a small mixer that plays the SPU
//                       and IOP voices (PS-ADPCM, signed 8-bit and 16-bit PCM) the way the hardware/IOP did;
//   sound_output.cpp    the sound thread: runs the frame at the hardware's pace, resamples and hands the PCM to the
//                       platform through port::start_audio.
#pragma once

#include <stdint.h>

namespace port_sound {

// --- sound_voices.cpp ----------------------------------------------------------------------------------------

// SNDSYSCAP voicesspumax. The SPU2 had 48; here a voice costs nothing until it plays, so there are as many as the
// library can name: its handles keep the voice in 8 bits, less the 16 IOP and 16 main CPU voices.
constexpr int kSpuVoices = 256 - 16 - 16;
constexpr int kIopVoices = 16; // SNDSYSCAP voicesiopcpumax
constexpr int kSpuRamSize = 0x200000; // the SPU2's sound RAM; SNDPLATFORM_memalloc(8, ...) addresses are offsets in it
// IOP sound memory (SNDPLATFORM_memalloc(0x100, ...)): addresses are kIopRamBase + an offset, so they stay small
// non-zero integers like the PS2's IOP addresses (the library keeps them in ints: SNDIPATCHHEADER::paudioramaddr).
constexpr int kIopRamBase = 0x00100000;
constexpr int kIopRamSize = 0x00200000;

// Sound RAM access for the downloads; false when the range is outside the memory.
bool spu_write(int address, const void* src, int size);
bool iop_write(int address, const void* src, int size);
// IOP memory allocation (first fit, 64-byte aligned); 0 when nothing fits. free returns 0, or -1 for an unknown block.
int iop_alloc(int size);
int iop_free(int address);
void iop_reset();

// Voice control. SPU voices are 0..kSpuVoices-1, IOP voices 0..kIopVoices-1 (the library's voice number minus
// sso.set.voicesspu). Called with the sound library's mutex held (or before the sound thread runs).
void spu_keyon(int voice, int address);
void spu_keyoff(int voice);
void spu_setpitch(int voice, unsigned int pitch); // the SPU2 pitch: 0x1000 plays at 48 kHz
void spu_setvol(int voice, float left, float right);
void spu_setdry(int voice, bool on);
bool spu_playing(int voice);  // keyed on and not ended
int spu_curaddr(int voice);   // the address of the block being played (the start address once ended or idle)

void iop_keyon(int voice, int address);
void iop_keyoff(int voice);
void iop_setpitch(int voice, unsigned int pitch, int iopRate); // 0x1000 plays at iopRate
void iop_setvol(int voice, float left, float right);
bool iop_playing(int voice);
int iop_curframe(int voice);

void voices_reset();
// Mixes every playing SPU and IOP voice into left/right (added) for frames at rate.
void voices_mix(float* left, float* right, int frames, int rate);

// --- sound_output.cpp ----------------------------------------------------------------------------------------

// Renders one frame of frames samples at the mix rate into left/right (zeroed by the caller).
using RenderFn = void (*)(float* left, float* right, int frames);
// Starts the sound thread: it calls render once per frame of blockFrames at mixRate, at the output device's pace
// (or the wall clock when there is none), and resamples the result to port::audio_rate().
// blockFrames is at most 0x200. render must do nothing (leave the buffers silent) once the platform is shut down: a
// thread output_stop had to leave behind may still call it once.
void output_start(int mixRate, int blockFrames, RenderFn render);
void output_stop(); // waits at most half a second

bool output_running();
int output_latency_ms(); // what is buffered between the mixer and the speakers

} // namespace port_sound
