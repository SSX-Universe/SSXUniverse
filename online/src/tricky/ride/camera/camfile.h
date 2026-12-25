// Copied from SSX Tricky's decomp (camera/camfile.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_CAMERA_CAMFILE_H
#define RIDE_CAMERA_CAMFILE_H

#include "riding.h"

namespace ssx::online::tricky::ride {
// The kinds of records in a camera file, in EA's words for them.
enum tCamFileKind {
    kCamFile_Camera = 0,
    kCamFile_AnimationScript = 1,
    kCamFile_DirectorScript = 2,
    kCamFile_Path = 3,
    kCamFile_Region = 4,
    kCamFile_Scene = 5,
    kCamFile_NumKinds = 6,
};

// The camera files (.cml): records of several kinds, found by their names. The places in a file are offsets from its start,
// -1 for none. Descriptive names, the types and their members.
struct tCamFileHeader {
    /* 0x00 */ int Unknown00; // another number in each file; nothing reads it
    /* 0x04 */ int First[kCamFile_NumKinds]; // the first record of each kind
    /* 0x1C */ int Root;     // of the tree of suffixes
};

// What stands in front of a record's data.
struct tCamFileRecord {
    /* 0x00 */ int Next;           // of the same kind
    /* 0x04 */ int NextWithSuffix; // with the same suffix
    /* 0x08 */ int Data;
    /* 0x0C */ int Hash;
    /* 0x10 */ char Name[16];
};

// A node of the tree of suffixes, each of which has two names.
struct tCamFileNode {
    /* 0x00 */ int Left;
    /* 0x04 */ int Right;
    /* 0x08 */ int First; // the first record with it
    /* 0x0C */ int Hash;  // of Name
    /* 0x10 */ int OtherHash;
    /* 0x14 */ char Unknown14[16]; // nothing reads it, and the files leave it unset
    /* 0x24 */ char Name[16];
};

// Descriptive name: the hash of a name in a camera file.
int getHash(const char* name, int length); // length 0: all of it
// Descriptive name: the address of an offset in a camera file.
void* getAddress(void** file, int offset);
// Descriptive name: finds a node of a camera file's tree by its second hash.
int findNodeByOtherHash(void** file, int offset, const char* name, int hash);
// Descriptive name: finds a node of a camera file's tree by its name.
int findNode(void** file, int offset, const char* name, int hash);
// Descriptive name: looks a name up in a camera file's tree by its second hash.
int findByOtherHash(void** file, const char* name);
// Descriptive name: looks a name up in a camera file's tree.
int findByName(void** file, const char* name);
// Descriptive name: finds a record of a camera file by its kind and name.
void* findRecord(void** file, const char* name, int kind);
// Descriptive name: finds a record of a camera file by its name among those of one node.
void* findRecordOfNode(void** file, const char* name, const char* suffix, int kind);
// Descriptive name: the first record of a kind in a camera file.
void* getFirstRecord(void** file, int kind);
// Descriptive name: the record after this one of the same kind in a camera file.
void* getNextRecord(void** file, void* data, int kind);

// ONLINE: the three files themselves are in tCameraWorld (camera/bxcamera.h).

} // namespace ssx::online::tricky::ride

#endif /* RIDE_CAMERA_CAMFILE_H */
