// Copied from SSX Tricky's decomp (snd/cmn/smidi.cpp, smidplay.cpp, smidaz.cpp, smidptch.cpp, sseq*.cpp and spantoaz.c): changed only to run in SSX Online (// ONLINE:).
#include "snd_internal.h"

namespace ssx::online::tricky::sound {
extern unsigned short sndpantoazimuthtab[128];

// Turns a pan from 0 (left) through 64 to 127 (right) into an azimuth.
int SNDI_pantoazimuth(int pan)
{
    return sndpantoazimuthtab[pan];
}

unsigned short sndpantoazimuthtab[128] = {
    0xC000, 0xC007, 0xC016, 0xC02F, 0xC052, 0xC07E, 0xC0B5, 0xC0F5,
    0xC13F, 0xC192, 0xC1EF, 0xC256, 0xC2C6, 0xC340, 0xC3C3, 0xC44F,
    0xC4E4, 0xC583, 0xC62A, 0xC6DB, 0xC794, 0xC856, 0xC921, 0xC9F4,
    0xCACF, 0xCBB3, 0xCC9E, 0xCD92, 0xCE8D, 0xCF90, 0xD09A, 0xD1AC,
    0xD2C5, 0xD3E4, 0xD50B, 0xD638, 0xD76C, 0xD8A6, 0xD9E5, 0xDB2B,
    0xDC77, 0xDDC8, 0xDF1E, 0xE079, 0xE1D9, 0xE33E, 0xE4A7, 0xE615,
    0xE786, 0xE8FB, 0xEA74, 0xEBF0, 0xED6F, 0xEEF1, 0xF076, 0xF1FD,
    0xF386, 0xF511, 0xF69E, 0xF82C, 0xF9BB, 0xFB4C, 0xFCDD, 0xFE6F,
    0x0000, 0x0198, 0x0330, 0x04C7, 0x065E, 0x07F4, 0x0988, 0x0B1B,
    0x0CAC, 0x0E3B, 0x0FC8, 0x1152, 0x12DA, 0x145F, 0x15E0, 0x175E,
    0x18D8, 0x1A4E, 0x1BC0, 0x1D2E, 0x1E97, 0x1FFB, 0x215A, 0x22B4,
    0x2408, 0x2557, 0x269F, 0x27E2, 0x291E, 0x2A53, 0x2B82, 0x2CAA,
    0x2DCB, 0x2EE4, 0x2FF7, 0x3101, 0x3204, 0x32FE, 0x33F1, 0x34DB,
    0x35BD, 0x3697, 0x3767, 0x382F, 0x38EE, 0x39A4, 0x3A51, 0x3AF4,
    0x3B8E, 0x3C1F, 0x3CA6, 0x3D24, 0x3D97, 0x3E01, 0x3E61, 0x3EB7,
    0x3F04, 0x3F46, 0x3F7E, 0x3FAC, 0x3FD0, 0x3FEA, 0x3FF9, 0x3FFF
};

// The MIDI events: the high half of the status byte.
#define MIDI_NOTEOFF 0x80
#define MIDI_NOTEON 0x90
#define MIDI_CONTROL 0xB0
#define MIDI_PROGRAM 0xC0
#define MIDI_PITCHBEND 0xE0
#define MIDI_META 0xF0
#define MIDIMETA_ENDOFTRACK 0x2F

// The controls that the player knows. The two for repeating are EA's own.
#define MIDICONTROL_VOLUME 7
#define MIDICONTROL_PAN 10
#define MIDICONTROL_REPEATSTART 20
#define MIDICONTROL_REPEATEND 30

// The slot of the sequence with this handle, the low 5 bits.
int SNDI_midigetseqindex(int handle)
{
    int index;

    if (handle < 0) {
        return SNDERR_BADPARAM;
    }
    index = handle & 31;
    if (index >= 16) {
        return SNDERR_BADPARAM;
    }
    if (sndms.ssi[index].seqhandle != handle) {
        return SNDERR_BADPARAM;
    }
    return index;
}

// Steps a sequence's fade and applies the volume to its notes. Returns 1 if that stopped the sequence.
int SNDI_midiupdatefade(int seqindex)
{
    SNDSEQINSTANCE* seq = &sndms.ssi[seqindex];

    seq->progvol += seq->fadepertick;
    if (seq->fadepertick < 0) {
        if (seq->progvol <= seq->fadetargetvol) {
            seq->progvol = seq->fadetargetvol;
            seq->fadepertick = 0;
        }
    } else if (seq->progvol >= seq->fadetargetvol) {
        seq->progvol = seq->fadetargetvol;
        seq->fadepertick = 0;
    }
    if (seq->progvol < 0) {
        SNDseqstop(seq->seqhandle);
        return 1;
    }
    for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
        SNDMIDIPARTIAL* partial = &sndms.smp[i];
        if (partial->seqindex == seqindex && partial->shandle >= 0) {
            SNDvol(partial->shandle, static_cast<int>(seq->smc[partial->channel].vol) * (seq->progvol >> 16) >> 7);
        }
    }
    return 0;
}

// 1 once none of a sequence's notes sounds any more.
int SNDI_midiseqover(int seqindex)
{
    int over = 1;

    for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
        SNDMIDIPARTIAL* partial = &sndms.smp[i];
        if (partial->seqindex == seqindex && partial->shandle >= 0 && !SNDover(partial->shandle)) {
            over = 0;
            break;
        }
    }
    return over;
}

// Takes the next free partial, round robin from the last one used, and plays the note on it; channel 9 uses the
// drum bank when the sequence has one.
void SNDI_midiparsenoteon(int seqindex, SNDMIDICHAN* smc, int channel, int key)
{
    SNDSEQINSTANCE* seq = &sndms.ssi[seqindex];
    SNDMIDIPARTIAL* partial = 0;
    SNDPLAYOPTS opts;
    int end = lastpartial + MIDI_NUMPARTIALS + 1;
    int found = 0;
    int i;
    int bank;
    int patch;

    for (i = ++lastpartial; i < end; i++) {
        lastpartial = i % MIDI_NUMPARTIALS;
        partial = &sndms.smp[lastpartial];
        if (SNDover(partial->shandle)) {
            found = 1;
            break;
        }
    }
    if (found) {
        SNDplaysetdef(&opts);
        opts.vol = static_cast<int>(smc->vol) * (seq->progvol >> 16) >> 7;
        opts.velocity = *seq->psongpos;
        unsigned short azimuth = smc->azimuth10 * 64;
        signed char bend = smc->bend;
        azimuth += seq->azimuth;
        opts.azimuth = azimuth;
        opts.pitchmult = seq->pitchmult;
        opts.bend = bend;
        if (channel == 9 && seq->drumbhandle >= 0) {
            opts.keynum = 60;
            bank = seq->drumbhandle;
            patch = key;
        } else {
            patch = smc->patch;
            bank = seq->bhandle;
            opts.keynum = key;
        }
        partial->shandle = SNDBANK_play(bank, patch, &opts);
        partial->velocity = *seq->psongpos++;
        if (partial->shandle >= 0) {
            partial->seqindex = seqindex;
            partial->channel = channel;
            partial->key = key;
        }
    } else {
        seq->psongpos++;
    }
}

// Releases a note.
void SNDI_midiparsenoteoff(int seqindex, int channel, int key)
{
    SNDSEQINSTANCE* seq = &sndms.ssi[seqindex];
    int i = 0;

    seq->psongpos++;
    do {
        SNDMIDIPARTIAL* partial = &sndms.smp[i];

        if (partial->seqindex == seqindex && partial->channel == channel && partial->key == key &&
            partial->velocity >= 0) {
            SNDrelease(partial->shandle);
            partial->velocity = -1;
            return;
        }
        i++;
    } while (i < MIDI_NUMPARTIALS);
}

// Handles a control event: volume and pan, for the notes that are sounding too, and the start and end of a part to repeat.
void SNDI_midiparsecontrol(int seqindex, SNDMIDICHAN* smc, int channel, int control)
{
    SNDSEQINSTANCE* seq = &sndms.ssi[seqindex];
    int i;

    if (control == MIDICONTROL_REPEATSTART) {
        seq->prepeatpos = ++seq->psongpos;
    } else if (control == MIDICONTROL_REPEATEND) {
        if (seq->numrepeats >= 127) {
            seq->numrepeats = *seq->psongpos;
        }
        if (seq->numrepeats != 0) {
            seq->numrepeats--;
            if (seq->prepeatpos) { // ONLINE: without a start it goes on
                seq->psongpos = seq->prepeatpos;
            }
        } else {
            seq->psongpos++;
        }
    } else if (control == MIDICONTROL_VOLUME) {
        smc->vol = *seq->psongpos++ & 0x7F; // ONLINE: whatever the file has
        for (i = 0; i < MIDI_NUMPARTIALS; i++) {
            SNDMIDIPARTIAL* partial = &sndms.smp[i];
            if (partial->seqindex == seqindex && partial->channel == channel) {
                SNDvol(partial->shandle, static_cast<int>(smc->vol) * (seq->progvol >> 16) >> 7);
            }
        }
    } else if (control == MIDICONTROL_PAN) {
        smc->azimuth10 = SNDI_pantoazimuth(*seq->psongpos++ & 0x7F) >> 6;
        for (i = 0; i < MIDI_NUMPARTIALS; i++) {
            SNDMIDIPARTIAL* partial = &sndms.smp[i];
            if (partial->seqindex == seqindex && partial->channel == channel) {
                SND3dpos(partial->shandle, ((smc->azimuth10 << 6) + seq->azimuth) & 0xFFFF, 0);
            }
        }
    } else {
        seq->psongpos++;
    }
}

// Bends a channel's notes. The value is 14 bits, the low half first; the library uses the high 7.
void SNDI_midiparsepitchbend(int seqindex, SNDMIDICHAN* smc, int channel, int lsb)
{
    SNDSEQINSTANCE* seq = &sndms.ssi[seqindex];
    int msb = *seq->psongpos++;

    smc->bend = ((msb << 7) + lsb) / 128;
    for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
        SNDMIDIPARTIAL* partial = &sndms.smp[i];
        if (partial->seqindex == seqindex && partial->channel == channel) {
            SNDpitchbend(partial->shandle, smc->bend);
        }
    }
}

// Runs the sequence's events that are due: peeks for the end of track first, then, once the delay has run out,
// parses events until one is followed by a delay or the sequence stops playing.
void SNDI_midiprocesstick(int seqindex)
{
    SNDSEQINSTANCE* seq = &sndms.ssi[seqindex];
    unsigned char delta;
    unsigned char status;
    unsigned char data;
    unsigned char* readpos;
    int hi;
    int channel;

    if (seq->psongend - seq->psongpos < 4) { // ONLINE: the song goes no further
        SNDseqstop(seq->seqhandle);
        return;
    }
    readpos = seq->psongpos;
    readpos++;
    seq->psongpos = readpos;
    seq->nextevent--;
    hi = *readpos & 0xF0;
    seq->psongpos = readpos + 1;
    data = readpos[1];
    seq->psongpos = readpos - 1;
    if (hi == MIDI_META && data == MIDIMETA_ENDOFTRACK) {
        if (SNDI_midiseqover(seqindex)) {
            SNDseqstop(seq->seqhandle);
        }
        return;
    }
    if (seq->nextevent != 0) {
        return;
    }
    for (;;) {
        SNDMIDICHAN* smc;
        if (seq->psongend - seq->psongpos < 4) { // ONLINE: the song goes no further
            SNDseqstop(seq->seqhandle);
            return;
        }
        delta = *seq->psongpos++;
        status = *seq->psongpos++;
        data = *seq->psongpos++;
        hi = status & 0xF0;
        channel = status & 0xF;
        smc = &seq->smc[channel];
        switch (hi) {
        case MIDI_NOTEON:
            SNDI_midiparsenoteon(seqindex, smc, channel, data);
            break;
        case MIDI_NOTEOFF:
            SNDI_midiparsenoteoff(seqindex, channel, data);
            break;
        case MIDI_CONTROL:
            SNDI_midiparsecontrol(seqindex, smc, channel, data);
            break;
        case MIDI_PITCHBEND:
            SNDI_midiparsepitchbend(seqindex, smc, channel, data);
            break;
        case MIDI_PROGRAM:
            smc->patch = data;
            break;
        case MIDI_META:
            if (data == MIDIMETA_ENDOFTRACK) {
                if (SNDI_midiseqover(seqindex)) {
                    SNDseqstop(seq->seqhandle);
                } else {
                    delta = 1;
                    seq->psongpos -= 3;
                    seq->nextevent++;
                }
            }
            break;
        }
        if (delta != 0) {
            break;
        }
        if (seq->status != SEQSTATUS_PLAYING) {
            break;
        }
    }
    seq->nextevent = delta;
}

// The 100 Hz client: steps every playing sequence as far as its tempo says.
void SNDI_midiserver(void)
{
    for (int i = 0; i < MIDI_NUMSEQS; i++) {
        SNDSEQINSTANCE* seq = &sndms.ssi[i];
        if (seq->status == SEQSTATUS_PLAYING) {
            if (seq->fadepertick != 0 && SNDI_midiupdatefade(i)) {
                continue;
            }
            unsigned int tick = seq->servertick * seq->tempo / 100;
            seq->servertick++;
            while (tick >= seq->miditick && seq->status == SEQSTATUS_PLAYING) {
                SNDI_midiprocesstick(i);
                seq->miditick++;
            }
        }
    }
}

int SNDmidiinit(void)
{
    for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
        SNDMIDIPARTIAL* partial = &sndms.smp[i];
        partial->channel = -1;
        partial->key = 0;
        partial->velocity = 0;
        partial->shandle = -1;
    }
    for (int j = 0; j < MIDI_NUMSEQS; j++) {
        SNDSEQINSTANCE* seq = &sndms.ssi[j];
        seq->seqhandle = -1;
        seq->status = SEQSTATUS_FREE;
    }
    SNDSYS_add100hzclient(SNDI_midiserver);
    return 0;
}

int SNDmidirestore(void)
{
    SNDmidistopall();
    SNDSYS_remove100hzclient(SNDI_midiserver);
    return 0;
}

// Stops every sequence.
int SNDmidistopall(void)
{
    for (int i = 0; i < MIDI_NUMSEQS; i++) {
        SNDseqstop(sndms.ssi[i].seqhandle);
    }
    return 0;
}

int SNDseqstop(int handle)
{
    int index = SNDI_midigetseqindex(handle);
    SNDSEQINSTANCE* seq;

    if (index < 0) {
        return index;
    }
    seq = &sndms.ssi[index];
    if (seq->status != SEQSTATUS_FREE) {
        for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
            SNDMIDIPARTIAL* partial = &sndms.smp[i];
            if (partial->seqindex == index) {
                if (partial->shandle >= 0) {
                    SNDstop(partial->shandle);
                }
                partial->channel = -1;
                partial->key = 0;
                partial->velocity = 0;
                partial->shandle = -1;
            }
        }
        seq->seqhandle = -1;
        seq->status = SEQSTATUS_STOPPED;
        return 0;
    }
    return -1;
}

int lastpartial = 0;
SNDMIDISTATE sndms = { { { 0 } } };

// Starts a MIDI sequence in a free slot; returns its handle, or SNDERR_NONEFREE when every slot is busy. The song may
// start with an 8-byte "MD" header or a 4-byte "MIDx" one.
int SNDMIDI_play(SNDPLAYOPTS* opts, const char* song, int bank, int drumbank)
{
    int result = SNDERR_NONEFREE;
    int i;

    const int size = FILE_datasize(song); // ONLINE
    const char* end = song + size;
    if (size >= 8 && song[0] == 'M' && song[1] == 'D') {
        song += 8;
    } else if (size >= 4 && memcmp(song, "MIDx", 4) == 0) {
        song += 4;
    }
    sndms.lasthandle += 32; // the low 5 bits are the slot
    if (sndms.lasthandle < 0) {
        sndms.lasthandle = 0;
    }
    for (i = 0; i < MIDI_NUMSEQS; i++) {
        SNDSEQINSTANCE* seq = &sndms.ssi[i];
        if (seq->seqhandle < 0) {
            seq->miditick = 0;
            seq->servertick = 0;
            seq->tempo = (opts->tempomult * 100) >> 12;
            seq->seqhandle = sndms.lasthandle | i;
            seq->psongpos = reinterpret_cast<unsigned char*>(const_cast<char*>(song));
            seq->psongend = reinterpret_cast<const unsigned char*>(end);
            seq->bhandle = bank;
            seq->drumbhandle = drumbank;
            seq->numrepeats = 255;
            seq->nextevent = 1;
            seq->fadepertick = 0;
            seq->prepeatpos = 0;
            seq->progvol = opts->vol << 16;
            seq->status = SEQSTATUS_PLAYING;
            seq->azimuth = opts->azimuth;
            seq->pitchmult = opts->pitchmult;
            for (int j = 0; j < MIDI_NUMCHANNELS; j++) {
                SNDMIDICHAN* smc = &seq->smc[j];
                smc->azimuth10 = 0;
                smc->vol = 127;
                smc->bend = 64;
                smc->patch = -1;
            }
            result = seq->seqhandle;
            break;
        }
    }
    return result;
}

// Sets a sequence's azimuth and moves the notes it is playing, each offset by its MIDI channel's azimuth.
int SNDMIDI_azimuth(int handle, int azimuth)
{
    int result = -1;
    int index = SNDI_midigetseqindex(handle);

    if (index < 0) {
        return index;
    }
    SNDSEQINSTANCE* seq = &sndms.ssi[index];
    if (azimuth == seq->azimuth) {
        result = 0;
    } else if (seq->status == SEQSTATUS_PLAYING) {
        seq->azimuth = azimuth;
        for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
            SNDMIDIPARTIAL* partial = &sndms.smp[i];
            if (partial->seqindex == index && partial->shandle >= 0) {
                azimuth = seq->azimuth + (seq->smc[partial->channel].azimuth10 << 6);
                SND3dpos(partial->shandle, static_cast<unsigned short>(azimuth), 0);
            }
        }
        result = 0;
    }
    return result;
}

// Sets a sequence's pitch and applies it to the notes it is playing.
int SNDMIDI_pitchmult(int handle, int pitch)
{
    int result = -1;
    int index = SNDI_midigetseqindex(handle);

    if (index < 0) {
        return index;
    }
    SNDSEQINSTANCE* seq = &sndms.ssi[index];
    if (pitch == seq->pitchmult) {
        result = 0;
    } else if (seq->status == SEQSTATUS_PLAYING) {
        seq->pitchmult = pitch;
        for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
            SNDMIDIPARTIAL* partial = &sndms.smp[i];
            if (partial->seqindex == index && partial->shandle >= 0) {
                SNDpitchmult(partial->shandle, pitch);
            }
        }
        result = 0;
    }
    return result;
}

// Fades a playing sequence to volume over fadeTime ticks (at least one). The volumes are 16.16 fixed point.
int SNDseqautovol(int handle, int fadeTime, int volume)
{
    SNDSEQINSTANCE* seq;
    int index;

    index = SNDI_midigetseqindex(handle);
    if (index < 0) {
        return index;
    }
    seq = &sndms.ssi[index];
    if (seq->status == SEQSTATUS_PLAYING) {
        if (fadeTime <= 0) {
            fadeTime = 1;
        }
        seq->fadetargetvol = volume << 16;
        seq->fadepertick = ((volume << 16) - seq->progvol) / fadeTime;
    }
    return 0;
}

// Pauses a playing sequence and stops its notes. Returns its status.
int SNDseqpause(int handle)
{
    int result;
    int index;
    int i;
    SNDSEQINSTANCE* seq;
    SNDMIDIPARTIAL* partial;

    index = SNDI_midigetseqindex(handle);
    if (index < 0) {
        SNDSYS_leavecritical();
        return index;
    }
    seq = &sndms.ssi[index];
    if (seq->status == SEQSTATUS_PLAYING) {
        seq->status = SEQSTATUS_PAUSED;
        for (i = 0; i < MIDI_NUMPARTIALS; i++) {
            partial = &sndms.smp[i];
            if (partial->seqindex == index && partial->shandle >= 0) {
                SNDstop(partial->shandle);
            }
        }
    }
    result = SNDseqstatus(handle);
    return result;
}

// Goes on with a paused sequence. Returns its status.
int SNDseqresume(int handle)
{
    int result;

    result = SNDI_midigetseqindex(handle);
    if (result < 0) {
        SNDSYS_leavecritical();
        return result;
    }
    if (sndms.ssi[result].status == SEQSTATUS_PAUSED) {
        sndms.ssi[result].status = SEQSTATUS_PLAYING;
    }
    result = SNDseqstatus(handle);
    return result;
}

// A sequence's SEQSTATUS_...
int SNDseqstatus(int handle)
{
    SNDSEQINSTANCE* seq;
    int status;

    status = SNDI_midigetseqindex(handle);
    if (status >= 0) {
        seq = &sndms.ssi[status];
        status = seq->status;
        if (seq->status == SEQSTATUS_PLAYING && seq->fadepertick) {
            status = SEQSTATUS_FADING;
        }
    }
    return status;
}

// Sets a playing sequence's volume at once, ending any fade, and applies it to the notes it is sounding.
int SNDseqvol(int handle, int volume)
{
    SNDSEQINSTANCE* seq;
    int result = 0;
    int index;

    index = SNDI_midigetseqindex(handle);
    if (index < 0) {
        return index;
    }
    seq = &sndms.ssi[index];
    seq->fadepertick = 0;
    if (seq->progvol != volume << 16) {
        if (seq->status == SEQSTATUS_PLAYING) {
            seq->progvol = volume << 16;
            for (int i = 0; i < MIDI_NUMPARTIALS; i++) {
                SNDMIDIPARTIAL* partial = &sndms.smp[i];
                if (partial->seqindex == index && partial->shandle >= 0) {
                    SNDvol(partial->shandle, static_cast<int>(seq->smc[partial->channel].vol) * volume >> 7);
                }
            }
        } else {
            result = -1;
        }
    }
    return result;
}

} // namespace ssx::online::tricky::sound
