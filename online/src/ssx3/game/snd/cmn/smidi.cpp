// Copied from SSX 3 (the decomp's src/snd/cmn/smidi.cpp, smidplay.cpp, smidaz.cpp, smidptch.cpp, sseq*.cpp and spantoaz.c).
#include "sound/ssxaudio.h"

#include <string.h>

namespace ssx::online::ssx3::game {

// The azimuth of each pan position.
unsigned short sndpantoazimuthtab[128] = {
    0xC000, 0xC007, 0xC016, 0xC02F, 0xC052, 0xC07E, 0xC0B5, 0xC0F5, 0xC13F, 0xC192, 0xC1EF, 0xC256,
    0xC2C6, 0xC340, 0xC3C3, 0xC44F, 0xC4E4, 0xC583, 0xC62A, 0xC6DB, 0xC794, 0xC856, 0xC921, 0xC9F4,
    0xCACF, 0xCBB3, 0xCC9E, 0xCD92, 0xCE8D, 0xCF90, 0xD09A, 0xD1AC, 0xD2C5, 0xD3E4, 0xD50B, 0xD638,
    0xD76C, 0xD8A6, 0xD9E5, 0xDB2B, 0xDC77, 0xDDC8, 0xDF1E, 0xE079, 0xE1D9, 0xE33E, 0xE4A7, 0xE615,
    0xE786, 0xE8FB, 0xEA74, 0xEBF0, 0xED6F, 0xEEF1, 0xF076, 0xF1FD, 0xF386, 0xF511, 0xF69E, 0xF82C,
    0xF9BB, 0xFB4C, 0xFCDD, 0xFE6F, 0x0000, 0x0198, 0x0330, 0x04C7, 0x065E, 0x07F4, 0x0988, 0x0B1B,
    0x0CAC, 0x0E3B, 0x0FC8, 0x1152, 0x12DA, 0x145F, 0x15E0, 0x175E, 0x18D8, 0x1A4E, 0x1BC0, 0x1D2E,
    0x1E97, 0x1FFB, 0x215A, 0x22B4, 0x2408, 0x2557, 0x269F, 0x27E2, 0x291E, 0x2A53, 0x2B82, 0x2CAA,
    0x2DCB, 0x2EE4, 0x2FF7, 0x3101, 0x3204, 0x32FE, 0x33F1, 0x34DB, 0x35BD, 0x3697, 0x3767, 0x382F,
    0x38EE, 0x39A4, 0x3A51, 0x3AF4, 0x3B8E, 0x3C1F, 0x3CA6, 0x3D24, 0x3D97, 0x3E01, 0x3E61, 0x3EB7,
    0x3F04, 0x3F46, 0x3F7E, 0x3FAC, 0x3FD0, 0x3FEA, 0x3FF9, 0x3FFF,
};

static int SNDI_pantoazimuth(int index)
{
    return sndpantoazimuthtab[index];
}

int SNDI_midigetseqindex(int handle)
{
    int index;

    if (handle < 0) {
        return -8;
    }
    index = handle & 0x1F;
    if (index >= 16) {
        return -8;
    }
    if (SoundWorld->Midi.ssi[index].seqhandle != handle) {
        return -8;
    }
    return index;
}

int SNDI_midiupdatefade(int seqindex)
{
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[seqindex];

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
    for (int i = 0; i < 24; i++) {
        SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
        if (partial->seqindex == seqindex && partial->shandle >= 0) {
            SoundWorld->Library->SNDvol(partial->shandle, seq->smc[partial->channel].vol * (seq->progvol >> 16) >> 7);
        }
    }
    return 0;
}

int SNDI_midiseqover(int seqindex)
{
    int over = 1;

    for (int i = 0; i < 24; i++) {
        SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
        if (partial->seqindex == seqindex && partial->shandle >= 0 && !SoundWorld->Library->SNDover(partial->shandle)) {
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
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[seqindex];
    SNDMIDIPARTIAL* partial = 0;
    SNDPLAYOPTS opts;
    int end = SoundWorld->Midi.lastpartial + 25;
    int found = 0;
    int i;
    int bank;
    int patch;

    for (i = ++SoundWorld->Midi.lastpartial; i < end; i++) {
        SoundWorld->Midi.lastpartial = i % 24;
        partial = &SoundWorld->Midi.smp[SoundWorld->Midi.lastpartial];
        if (SoundWorld->Library->SNDover(partial->shandle)) {
            found = 1;
            break;
        }
    }
    if (found) {
        SNDplaysetdef(&opts);
        opts.vol = smc->vol * (seq->progvol >> 16) >> 7;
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
        partial->shandle = SoundWorld->Library->SNDBANK_play(bank, patch, &opts);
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

void SNDI_midiparsenoteoff(int seqindex, int channel, int key)
{
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[seqindex];

    seq->psongpos++;
    for (int i = 0; i < 24; i++) {
        SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
        if (partial->seqindex == seqindex && partial->channel == channel && partial->key == key &&
            partial->velocity >= 0) {
            SoundWorld->Library->SNDrelease(partial->shandle);
            partial->velocity = -1;
            break;
        }
    }
}

void SNDI_midiparsecontrol(int seqindex, SNDMIDICHAN* smc, int channel, int control)
{
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[seqindex];
    int i;

    if (control == 20) {
        seq->prepeatpos = ++seq->psongpos;
    } else if (control == 30) {
        if (seq->numrepeats >= 127) {
            seq->numrepeats = *seq->psongpos;
        }
        if (seq->numrepeats != 0) {
            seq->numrepeats--;
            seq->psongpos = seq->prepeatpos;
        } else {
            seq->psongpos++;
        }
    } else if (control == 7) {
        smc->vol = *seq->psongpos++ & 0x7F;
        for (i = 0; i < 24; i++) {
            SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
            if (partial->seqindex == seqindex && partial->channel == channel) {
                SoundWorld->Library->SNDvol(partial->shandle, smc->vol * (seq->progvol >> 16) >> 7);
            }
        }
    } else if (control == 10) {
        smc->azimuth10 = SNDI_pantoazimuth(*seq->psongpos++ & 0x7F) >> 6;
        for (i = 0; i < 24; i++) {
            SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
            if (partial->seqindex == seqindex && partial->channel == channel) {
                SoundWorld->Library->SND3dpos(partial->shandle, ((smc->azimuth10 << 6) + seq->azimuth) & 0xFFFF, 0);
            }
        }
    } else {
        seq->psongpos++;
    }
}

void SNDI_midiparsepitchbend(int seqindex, SNDMIDICHAN* smc, int channel, int lsb)
{
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[seqindex];
    int msb = *seq->psongpos++;

    smc->bend = ((msb << 7) + lsb) / 128;
    for (int i = 0; i < 24; i++) {
        SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
        if (partial->seqindex == seqindex && partial->channel == channel) {
            SoundWorld->Library->SNDpitchbend(partial->shandle, smc->bend);
        }
    }
}

// Runs the sequence's events that are due: peeks for the end of track first, then, once the delay has run out,
// parses events until one is followed by a delay or the sequence stops playing.
void SNDI_midiprocesstick(int seqindex)
{
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[seqindex];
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
    if (hi == 0xF0 && data == 0x2F) {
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
        if (seq->psongend - seq->psongpos < 4) { // ONLINE: as above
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
        case 0x90:
            SNDI_midiparsenoteon(seqindex, smc, channel, data);
            break;
        case 0x80:
            SNDI_midiparsenoteoff(seqindex, channel, data);
            break;
        case 0xB0:
            SNDI_midiparsecontrol(seqindex, smc, channel, data);
            break;
        case 0xE0:
            SNDI_midiparsepitchbend(seqindex, smc, channel, data);
            break;
        case 0xC0:
            smc->patch = data;
            break;
        case 0xF0:
            if (data == 0x2F) {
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
        if (seq->status != 3) {
            break;
        }
    }
    seq->nextevent = delta;
}

void SNDI_midiserver()
{
    for (int i = 0; i < 16; i++) {
        SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[i];
        if (seq->status == 3) {
            if (seq->fadepertick != 0 && SNDI_midiupdatefade(i)) {
                continue;
            }
            unsigned int tick = seq->servertick * seq->tempo / 100;
            seq->servertick++;
            while (tick >= seq->miditick && seq->status == 3) {
                SNDI_midiprocesstick(i);
                seq->miditick++;
            }
        }
    }
}

int SNDmidiinit()
{
    for (int i = 0; i < 24; i++) {
        SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
        partial->channel = -1;
        partial->key = 0;
        partial->velocity = 0;
        partial->shandle = -1;
    }
    for (int j = 0; j < 16; j++) {
        SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[j];
        seq->seqhandle = -1;
        seq->status = 0;
    }
    return 0;
}

int SNDmidirestore()
{
    SNDmidistopall();
    return 0;
}

int SNDmidistopall()
{
    for (int i = 0; i < 16; i++) {
        SNDseqstop(SoundWorld->Midi.ssi[i].seqhandle);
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
    seq = &SoundWorld->Midi.ssi[index];
    if (seq->status != 0) {
        for (int i = 0; i < 24; i++) {
            SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
            if (partial->seqindex == index) {
                if (partial->shandle >= 0) {
                    SoundWorld->Library->SNDstop(partial->shandle);
                }
                partial->channel = -1;
                partial->key = 0;
                partial->velocity = 0;
                partial->shandle = -1;
            }
        }
        seq->seqhandle = -1;
        seq->status = 2;
        return 0;
    }
    return -1;
}

// Starts a MIDI sequence in a free slot; returns its handle, or -9 when every slot is busy. bank is the address
// of the song data, which may start with an 8-byte "MD" header or a 4-byte "MIDx" one.
int SNDMIDI_play(SNDPLAYOPTS* opts, const char* song, int patch, int unknown)
{
    size_t size = 0;
    unsigned char* data = reinterpret_cast<unsigned char*>(const_cast<char*>(SoundWorld->Library->FILE_data(song, &size))); // ONLINE: and its length
    if (!data) {
        return -9;
    }
    unsigned char* end = data + size;
    int result = -9;
    int i;

    if (size >= 8 && data[0] == 'M' && data[1] == 'D') {
        data += 8;
    } else if (size >= 4 && memcmp(data, "MIDx", 4) == 0) {
        data += 4;
    }
    SoundWorld->Midi.lasthandle += 0x20;
    if (SoundWorld->Midi.lasthandle < 0) {
        SoundWorld->Midi.lasthandle = 0;
    }
    for (i = 0; i < 16; i++) {
        SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[i];
        if (seq->seqhandle < 0) {
            seq->miditick = 0;
            seq->servertick = 0;
            seq->tempo = (opts->tempomult * 100) >> 12;
            seq->seqhandle = SoundWorld->Midi.lasthandle | i;
            seq->psongpos = data;
            seq->psongend = end;
            seq->bhandle = patch;
            seq->drumbhandle = unknown;
            seq->numrepeats = 0xFF;
            seq->nextevent = 1;
            seq->fadepertick = 0;
            seq->prepeatpos = 0;
            seq->progvol = opts->vol << 16;
            seq->status = 3;
            seq->azimuth = opts->azimuth;
            seq->pitchmult = opts->pitchmult;
            for (int j = 0; j < 16; j++) {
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
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[index];
    if (azimuth == seq->azimuth) {
        result = 0;
    } else if (seq->status == 3) {
        seq->azimuth = azimuth;
        for (int i = 0; i < 24; i++) {
            SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
            if (partial->seqindex == index && partial->shandle >= 0) {
                azimuth = seq->azimuth + (seq->smc[partial->channel].azimuth10 << 6);
                SoundWorld->Library->SND3dpos(partial->shandle, (unsigned short)azimuth, 0);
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
    SNDSEQINSTANCE* seq = &SoundWorld->Midi.ssi[index];
    if (pitch == seq->pitchmult) {
        result = 0;
    } else if (seq->status == 3) {
        seq->pitchmult = pitch;
        for (int i = 0; i < 24; i++) {
            SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
            if (partial->seqindex == index && partial->shandle >= 0) {
                SoundWorld->Library->SNDpitchmult(partial->shandle, pitch);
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
    seq = &SoundWorld->Midi.ssi[index];
    if (seq->status == 3) {
        if (fadeTime <= 0) {
            fadeTime = 1;
        }
        seq->fadetargetvol = volume << 16;
        seq->fadepertick = ((volume << 16) - seq->progvol) / fadeTime;
    }
    return 0;
}

int SNDseqpause(int handle)
{
    int result;
    int index;
    int i;
    SNDSEQINSTANCE* seq;
    SNDMIDIPARTIAL* partial;

    index = SNDI_midigetseqindex(handle);
    if (index < 0) {
        return index;
    }
    seq = &SoundWorld->Midi.ssi[index];
    // 3 is playing, 5 is paused (SNDseqresume undoes this).
    if (seq->status == 3) {
        seq->status = 5;
        for (i = 0; i < 24; i++) {
            partial = &SoundWorld->Midi.smp[i];
            if (partial->seqindex == index && partial->shandle >= 0) {
                SoundWorld->Library->SNDstop(partial->shandle);
            }
        }
    }
    result = SNDseqstatus(handle);
    return result;
}

int SNDseqresume(int handle)
{
    int result;

    result = SNDI_midigetseqindex(handle);
    if (result < 0) {
        return result;
    }
    // 5 is paused (SNDseqpause), 3 is playing.
    if (SoundWorld->Midi.ssi[result].status == 5) {
        SoundWorld->Midi.ssi[result].status = 3;
    }
    result = SNDseqstatus(handle);
    return result;
}

int SNDseqstatus(int handle)
{
    SNDSEQINSTANCE* seq;
    int status;

    status = SNDI_midigetseqindex(handle);
    if (status >= 0) {
        seq = &SoundWorld->Midi.ssi[status];
        status = seq->status;
        if (seq->status == 3 && seq->fadepertick) {
            status = 6;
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
    seq = &SoundWorld->Midi.ssi[index];
    seq->fadepertick = 0;
    if (seq->progvol != volume << 16) {
        if (seq->status == 3) {
            seq->progvol = volume << 16;
            for (int i = 0; i < 24; i++) {
                SNDMIDIPARTIAL* partial = &SoundWorld->Midi.smp[i];
                if (partial->seqindex == index && partial->shandle >= 0) {
                    SoundWorld->Library->SNDvol(partial->shandle, seq->smc[partial->channel].vol * volume >> 7);
                }
            }
        } else {
            result = -1;
        }
    }
    return result;
}

} // namespace ssx::online::ssx3::game
