// Copied from SSX Tricky's decomp (include/spch.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SPCH_H
#define TRICKY_SOUND_SPCH_H

#include "soundworld.h"

namespace ssx::online::tricky::sound {
// EA's speech library (SPCH), exposed as plain C.

// The speech library's start-up calls (names from SSX 3).
int SPCH_GetSampleDataRate(int sampleRate, int sampleBits, unsigned int mode);
// PORT: the request is a pointer, to the library's own record (games/tricky/port; as SSX 3's port)
int SPCH_Init(int (*sampleRequest)(const void*), int gameSeed, int sampleDataRate);
int SPCH_GetBankPtrMemSize(int numBanks);
void SPCH_InitBankMem(int numBanks, void* bankMem);

// Adds a loaded bank header to the library and returns its bank handle.
int SPCH_AddBank(void* header);

// Frees a bank the library was given (unnamed; 0x002BB2B0).
void SPCH_FreeBank(int bank);

// Takes a speech channel index or sample handle.
int SPCH_Play(int channel);

// Shuts the speech library down.
void SPCH_Deinit(void);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SPCH_H */
