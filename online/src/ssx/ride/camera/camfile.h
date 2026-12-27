// Copied from SSX (2000)'s decomp (camera/camfile.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_CAMERA_CAMFILE_H
#define RIDE1_CAMERA_CAMFILE_H

#include "riding.h"

namespace ssx::online::ssx1::ride {
// From the SSX Tricky decomp (GlitcherOG/SSXTrickyDecomp, commit 14b0829, 2026-12-24) and changed to this
// game's code: no null check in the lookups, and the record table is at the start of the header. Descriptive file name
// (the real one isn't known).

// The camera files (.cml): records of several kinds, found by their names. The places in a file are offsets
// from its start, -1 for none. Descriptive names, the types and their members.
struct tCamFileHeader {
    /* 0x00 */ int First[6]; // the first record of each kind
    /* 0x18 */ int Root;     // of the tree of suffixes
};

// What stands in front of a record's data.
struct tCamFileRecord {
    /* 0x00 */ int Next;           // of the same kind
    /* 0x04 */ int NextWithSuffix; // with the same suffix
    /* 0x08 */ int Data;
    /* 0x0C */ int Hash;
    /* 0x10 */ char Name[16];
};

// A node of the tree of suffixes.
struct tCamFileNode {
    /* 0x00 */ int Left;
    /* 0x04 */ int Right;
    /* 0x08 */ int First; // the first record with it
    /* 0x0C */ int Hash;  // of Name
    /* 0x10 */ char Name[16];
};

int getHash(const char* name, int length); // the hash of a name; length 0: all of it
void* getAddress(void** file, int offset);
int findNode(void** file, int offset, const char* name, int hash); // the node with this name
int findByName(void** file, const char* name);
void* findRecord(void** file, const char* name, int kind); // the data of a record
void* findRecordOfNode(void** file, const char* name, const char* suffix, int kind); // the same with a suffix
void* getFirstRecord(void** file, int kind); // the data of the kind's first record
void* getNextRecord(void** file, void* data, int kind); // the data after it
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_CAMERA_CAMFILE_H */
