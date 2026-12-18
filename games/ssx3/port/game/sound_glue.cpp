// The rest of what the sound library needs from the excluded PS2 units (snd/ps2/snddrv.cpp, snd/ps2/dtsencoder.c)
// and the linkage shims between units the decomp built as C and their C++ callers.
#include "common.h"
#include "snd.h"
#include "sndblkdecf.h"
#include "sndsystem.h"

// The fast RAM the software mixer took for its buffers (MIX_create sets it; .bss in retail).
unsigned int D_00515D24;

// The CODA decoders' allocation hooks (Snd::CODASetNew / CODASetDelete set them; .bss in retail).
namespace Snd {
void* (*CODANew[1])(unsigned int size);
void (*CODADelete[1])(void* p);
} // namespace Snd

// The PS2's sound server hook between the 100 Hz clients and the channels: empty in retail (jr ra).
void iSNDserve() {}

// Links the DTS encoder into the platform layer. The port outputs PCM and has no encoder (dtsencoder.c is left
// out; SNDPLATFORM_outputset treats S/PDIF mode 2 as mode 1), so there is nothing to link.
void SNDSYS_linkdtsencoder() {}

// snd/mix/sfir.c calls the C++ SNDI_sin/SNDI_cos by their PS2-mangled names.
extern "C" float SNDI_sin__Ff(float x)
{
    return SNDI_sin(x);
}

extern "C" float SNDI_cos__Ff(float x)
{
    return SNDI_cos(x);
}

// snd/cmn/spantoaz.c defines the C++ SNDI_pantoazimuth under its PS2-mangled name.
extern "C" int SNDI_pantoazimuth__Fi(int index);

int SNDI_pantoazimuth(int pan)
{
    return SNDI_pantoazimuth__Fi(pan);
}

// snd/cmn/sexithndl.c defines the C++ SNDREAL_exithandler under its PS2-mangled name and calls Snd::System::Restore
// under its own.
extern "C" int SNDREAL_exithandler__Fv(void);

void SNDREAL_exithandler()
{
    SNDREAL_exithandler__Fv();
}

extern "C" int Restore__Q23Snd6System(void)
{
    return Snd::System::Restore();
}

// av/ps2/ps2audioplayer.cpp defines SetAudioPitch returning int; av/ps2/ps2avplayer.cpp declares it returning void.
// Under the MSVC ABI the return type is part of the name, so sound_avpitch.cpp defines the void one through this.
extern int SetAudioPitch(void* audio, unsigned int pitch);

extern "C" int port_sound_SetAudioPitch(void* audio, unsigned int pitch)
{
    return SetAudioPitch(audio, pitch);
}
