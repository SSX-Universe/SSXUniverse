// Copied from SSX Tricky's decomp (include/pathxsnd.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_PATHXSND_H
#define TRICKY_SOUND_PATHXSND_H

#include "path.h"

namespace ssx::online::tricky::sound {
// The player functions EA PathFinder calls, on the game's side: they are linked in sound/musicsys (the allocation tags
// there name the file libs/pathxSND.c). Plain C names, because the library is C.

typedef struct SNDPLAYOPTS SNDPLAYOPTS;

int PATH_milliseconds(void);                       // the time in ms
int PATHI_memsize(int requests, int priority); // the memory a stream needs
// Descriptive name: Closes a PATH sound slot's bank or stream.
void pathxSND_close(int index);               // closes a player
// Descriptive name: whether a slot can take another request.
int pathxSND_canqueue(int index);
// Descriptive name: Returns the time left in ms of a PATH sound slot, bank or stream, never below 0.
int GetPathTimeRemaining(int index);                // the time left in its queue
// Descriptive name: Clears the PATH sound slots and starts the timer client and the update task.
void pathxSND_create(int (*timerCallback)(void), void (*callback)(void), void (*shutdown)(void));
// Descriptive name: Removes the timer client and the update task of the PATH sound.
void pathxSND_destroy(void);
// Descriptive name: Releases the hold on a stream slot's request.
void pathxSND_releasehold(int index, int hold);
// Descriptive name: Fades a PATH sound slot to a volume.
int pathxSND_fade(int index, int volume, int time); // fades a player's volume
// Descriptive name: would set a slot's volume; does nothing.
int pathxSND_setvolume(int index, int volume);
// Descriptive name: Pauses or resumes a PATH sound slot through its pitch.
int pathxSND_pause(int index, signed char pause);
// Descriptive name: Stops a PATH sound slot.
int pathxSND_stop(int index); // stops a player
// Opens a player (SSX 3's name).
int PATHI_createplayer(const char* path, SNDPLAYOPTS* opts, int requests, int maxchunks, void* mem, int size);
// Descriptive name: how much of a slot's request was played and how much is left, in ms.
int pathxSND_getposition(int index, int* played, int* left);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_PATHXSND_H */
