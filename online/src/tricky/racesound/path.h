// Copied from SSX Tricky's decomp (include/path.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_PATH_H
#define TRICKY_SOUND_PATH_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
// EA PathFinder, the interactive music library: its public functions. The names are SSX 3's (src/lib/path), whose
// version of the library is later. A track handle has the project's bit in bits 24-27 and the track's in bits 0-23.

// What PATH_status fills in. Size 0x14.
typedef struct PATHSTATUS {
    int playingnode;
    int nodeduration;
    int timeleftinnode;
    int playingpart;
    int nextnode; // descriptive: the track's node, which is ahead of the one playing
} PATHSTATUS;

int PATH_validmapfile(const char* pmap, int size); // ONLINE: everything in it leads somewhere (pathcheck.cpp)
int PATH_addmapfile(char* pmap);
int PATH_createstream(int project, int track, char* path, int latency, void* opts, int requests, int maxchunks,
                      char* mem, int size);
int PATH_streammemsize(int count, int priority);
void PATH_setprojectparms(unsigned int projects, int servicestep, int servicestepB);
int PATH_latency(int trackhandle, int latency);
int PATH_getplayer(int trackhandle);
int PATH_status(int trackhandle, PATHSTATUS* psps);
int PATH_control(int tracks, unsigned int controller);
void PATH_clearallevents(int projects);
int PATH_numevents(unsigned int projects);
int PATH_event(int tracks, short eventID, int priority);
int PATH_branchto(int tracks, int node, signed char immediate);
int PATH_destroy(int trackhandle);
void PATH_pause(int tracks, signed char pause);
void PATH_stop(int tracks);
void PATH_volume(int tracks, signed char scale);
void PATH_fade(int tracks, int volume, int milliseconds);
int PATH_numtracks(unsigned int projects);
int PATH_shutdown(void);

// Descriptive names: sets what is told each control node that a track passes; the first pending event's number, or -1.
void PATH_setnodecallback(void (*callback)(int project, int node));
int PATH_nextevent(int projects, unsigned int* time);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_PATH_H */
