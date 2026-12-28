#pragma once

// The sound library that EA's games of the time were built on, by its functions' names, and what of the files, the memory and the
// time their sound systems use: soundlib.cpp has them over the online engine's stage. This file is ours. All of it is for one race
// at a time (SoundLibrary::Now).
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace ssx::online::ea::snd {

// ---- Memory and files (soundlib.cpp). Where a block goes means nothing here.

enum { MEMF_FROMTOP = 0 };
void* _MEM_allocz(const char* name, int size, int flags);
void* REAL__MEM_alloc(const char* name, int size, int flags);
void REAL__MEM_free(void* block); // of these, or of FILE_loadz
inline void MEM_clear(void* block, int size) { memset(block, 0, static_cast<size_t>(size)); }

// "|name" is in the game's archives, anything else a file of the install.
int FILE_exists(const char* name);
int FILE_size(const char* name);
int FILE_loadat(const char* name, void* address, int maxsize);
char* FILE_loadz(const char* name, int memflags);
void* FILE_loadbigheader(const char* name, int memflags);
// ONLINE: how much is left from here to the end of the block this is in, 0 in none; whether so much is there.
int FILE_datasize(const void* data);
inline bool FILE_holds(const void* data, int size) { return size >= 0 && FILE_datasize(data) >= size; }
// The files in a loaded archive, or in the one a header is of.
int BIG_count(const void* archive);
int BIG_locateentry(const void* header, const char* name, int index, int* offset, int* size);
const char* BIG_locateentryz(const void* archive, const char* name, int index, int* offset, int* size); // the entry's name
char* BIG_locatez(const void* archive, const char* name);

inline int stricmp_(const char* a, const char* b)
{
    for (;; a++, b++) {
        const int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a, y = *b >= 'A' && *b <= 'Z' ? *b + 32 : *b;
        if (x != y || !x) {
            return x - y;
        }
    }
}
inline void bxLogPrint(const char*, ...) {}

// ---- Time

inline constexpr int TIMERhz = 100;
int TIMER_gettick(void);
inline void TIMER_waitticks(int) {}
void SYNCTASK_add(int (*func)(void), int interval, int delay);
void SYNCTASK_del(int (*func)(void));
inline int SYNCTASK_run(int) { return 0; }

// ---- The sound library (snd.h)

typedef struct SNDPLAYOPTS {
    signed char vol;
    signed char bend;
    signed char fxlevel0;
    signed char keynum;
    signed char velocity;
    char Unknown05[3]; // nothing uses it
    unsigned short azimuth;
    short elevation;
    unsigned short pitchmult; // these three are 4.12 fixed point
    unsigned short timemult;
    unsigned short tempomult;
    unsigned short pad2;
    unsigned short lowpasscutoff;
    unsigned short highpasscutoff;
} SNDPLAYOPTS;
int SNDplaysetdef(SNDPLAYOPTS* opts);

#define REQUESTSTATE_WAITING 0 // none of it has been read yet
#define REQUESTSTATE_QUEUED 1
#define REQUESTSTATE_PLAYING 2
#define REQUESTSTATE_FINISHED 3
typedef struct SNDREQUESTSTATUS { // in ms
    int state;
    int currenttime;
    int timetoend;
    int timebuffered;
} SNDREQUESTSTATUS;
typedef struct SNDSTREAMSTATUS {
    int outstandingrequests; // zero while there is no current request
    int currentrequest;
    int timebuffered;
} SNDSTREAMSTATUS;
enum { SNDERR_NOMEMORY = -6, SNDERR_BADPARAM = -8, SNDERR_NONEFREE = -9, SNDERR_QUEUEFULL = -13, SNDERR_BANKLOCKED = -18 };

inline void SNDSYS_entercritical(void) {} // everything is on one thread
inline void SNDSYS_leavecritical(void) {}
void SNDSYS_add100hzclient(void (*callback)(void));
void SNDSYS_remove100hzclient(void (*callback)(void));
int SNDmastervol(int volume);

// The banks: ONLINE, loaded by name. SNDbankready is 1 once a bank is there, 0 while it is being read, -1 if it can't be.
int SNDbankload(const char* name);
// Ours: what bank `bank` has nothing in the place of is played from `from` instead.
void SNDbankfillfrom(int bank, const char* from);
int SNDbankready(int bank);
int SNDbankremove(int bank);
int SNDbankinuse(int bank);
int SNDBANK_play(int bank, int patch, SNDPLAYOPTS* opts);
int SNDBANK_patchinfo(int bank, int patch, void* format, void* info, unsigned int* samples);

int SNDover(int handle);
int SNDstop(int handle);
int SNDrelease(int handle);
int SNDvol(int handle, int volume);
int SNDautovol(int handle, int fadetime, int volume); // in hundredths of a second; -1: until it stops
int SND3dpos(int handle, int azimuth, int elevation);
int SNDpitchmult(int handle, int pitch);
int SNDpitchbend(int handle, int bend);
int SNDtimeremaining(int handle); // in hundredths of a second

inline int SNDSTRM_overhead(int, int) { return 0; }
int SNDSTRM_create(SNDPLAYOPTS* opts, int requests, int packets, void* buffer, int size);
int SNDSTRM_destroy(int stream);
int SNDSTRM_queuefile(int stream, int holdtime, const char* name, int offset); // held while the time is below 0
int SNDSTRM_replacefile(int stream, int holdtime, const char* name, int offset); // in place of all that it has
int SNDSTRM_modifyhold(int request, int holdtime);
int SNDSTRM_purge(int stream);
int SNDSTRM_status(int stream, SNDSTREAMSTATUS* status);
int SNDSTRM_requeststatus(int request, SNDREQUESTSTATUS* status);
int SNDSTRM_vol(int stream, int volume);
int SNDSTRM_autovol(int stream, int fadetime, int volume); // in ms
int SNDSTRM_setazimuth(int stream, int azimuth, int elevation);
int SNDSTRM_pitchmult(int stream, int pitch);

unsigned int BXrand(); // each player's own: what is heard decides nothing

} // namespace ssx::online::ea::snd
