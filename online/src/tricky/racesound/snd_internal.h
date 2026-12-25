// Copied from SSX Tricky's decomp (include/snd_internal.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SND_INTERNAL_H
#define TRICKY_SOUND_SND_INTERNAL_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
#define MIDI_NUMSEQS 16
#define MIDI_NUMCHANNELS 16 // descriptive name
#define MIDI_NUMPARTIALS 24

// SNDSEQINSTANCE::status, and what SNDseqstatus returns. Descriptive names.
#define SEQSTATUS_FREE 0
#define SEQSTATUS_STOPPED 2
#define SEQSTATUS_PLAYING 3
#define SEQSTATUS_PAUSED 5
#define SEQSTATUS_FADING 6 // only returned

// One MIDI channel of a sequence (PSP debug info, like the three structs after it).
typedef struct SNDMIDICHAN {
    unsigned int azimuth10 : 10;
    unsigned int vol : 7;
    unsigned int bend : 7;
    int patch : 8;
} SNDMIDICHAN;

// A MIDI sequence.
typedef struct SNDSEQINSTANCE {
    unsigned int servertick;
    unsigned int miditick;
    unsigned char* psongpos;
    const unsigned char* psongend; // ONLINE: one past the last of the song
    unsigned char* prepeatpos;
    int seqhandle;
    int progvol; // 16.16 fixed point
    int fadepertick;
    int fadetargetvol;
    unsigned short azimuth;
    unsigned short pitchmult;
    unsigned short tempo;
    unsigned char numrepeats;
    unsigned char nextevent; // ticks until it
    signed char status;      // SEQSTATUS_...
    char pad[3];
    short bhandle;
    short drumbhandle; // negative: channel 9 uses bhandle too
    SNDMIDICHAN smc[MIDI_NUMCHANNELS];
} SNDSEQINSTANCE;

// A note a sequence is playing.
typedef struct SNDMIDIPARTIAL {
    int shandle; // negative when free
    signed char seqindex;
    signed char channel;
    signed char key;
    signed char velocity;
} SNDMIDIPARTIAL;

// The MIDI player's state.
typedef struct SNDMIDISTATE {
    SNDSEQINSTANCE ssi[MIDI_NUMSEQS];
    SNDMIDIPARTIAL smp[MIDI_NUMPARTIALS];
    int lasthandle;
} SNDMIDISTATE;

extern SNDMIDISTATE sndms;
extern int lastpartial;
int SNDI_pantoazimuth(int pan);
int SNDI_midigetseqindex(int handle);
void SNDI_midiserver(void);
int SNDmidistopall(void);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SND_INTERNAL_H */
