// Copied from SSX (2000)'s decomp (camera/camfile.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "camera/camfile.h"
#include "camera/camera.h"
#include <string.h>
#include "outside.h"

namespace ssx::online::ssx1::ride {
// The hash of a name, by which the files find it. length 0 takes all of it.
int getHash(const char* name, int length)
{
    int left = length ? length : -1;
    int hash = 0;
    int letter = *name;
    while (letter && left) {
        hash = (hash << 23) ^ (hash >> 7) ^ letter;
        letter = *++name;
        left--;
    }
    return hash;
}

// The address of an offset in the file.
void* getAddress(void** file, int offset)
{
    return static_cast<char*>(*file) + offset;
}

// The offset of the node with the name in the tree below the one at offset, or -1. The tree is not sorted by the hash
// as far as this goes: both sides are searched.
int findNode(void** file, int offset, const char* name, int hash)
{
    tCamFileNode* node = static_cast<tCamFileNode*>(getAddress(file, offset));
    if (node->Left != -1) {
        int found = findNode(file, node->Left, name, hash);
        if (found != -1) {
            return found;
        }
    }
    if (node->Right != -1) {
        int found = findNode(file, node->Right, name, hash);
        if (found != -1) {
            return found;
        }
    }
    if (node->Hash == hash && libc__strcmp(node->Name, name) == 0) {
        return offset;
    }
    return -1;
}

// The offset of the node with the name, or -1.
int findByName(void** file, const char* name)
{
    int root = static_cast<tCamFileHeader*>(*file)->Root;
    if (root != -1) {
        return findNode(file, root, name, getHash(name, 0));
    }
    return -1;
}

// The data of the record of a kind with the name, or 0.
void* findRecord(void** file, const char* name, int kind)
{
    int offset = static_cast<tCamFileHeader*>(*file)->First[kind];
    if (offset != -1) {
        int hash = getHash(name, 0);
        do {
            tCamFileRecord* record = static_cast<tCamFileRecord*>(getAddress(file, offset));
            if (record->Hash == hash && libc__strcmp(record->Name, name) == 0) {
                return getAddress(file, record->Data);
            }
            offset = record->Next;
        } while (offset != -1);
    }
    return 0;
}

// The data of the name's record among those with the suffix, or 0. The kind isn't checked.
void* findRecordOfNode(void** file, const char* name, const char* suffix, int kind)
{
    int offset = findByName(file, suffix);
    if (offset != -1) {
        offset = static_cast<tCamFileNode*>(getAddress(file, offset))->First;
        if (offset != -1) {
            int hash = getHash(name, 0);
            do {
                tCamFileRecord* record = static_cast<tCamFileRecord*>(getAddress(file, offset));
                if (record->Hash == hash && libc__strcmp(record->Name, name) == 0) {
                    return getAddress(file, record->Data);
                }
                offset = record->NextWithSuffix;
            } while (offset != -1);
        }
    }
    return 0;
}

// The data of the kind's first record, or 0.
void* getFirstRecord(void** file, int kind)
{
    int offset = static_cast<tCamFileHeader*>(*file)->First[kind];
    if (offset != -1) {
        return getAddress(file, static_cast<tCamFileRecord*>(getAddress(file, offset))->Data);
    }
    return 0;
}

// The data of the record after the one whose data this is, or 0.
void* getNextRecord(void** file, void* data, int kind)
{
    int offset = static_cast<tCamFileRecord*>(data)[-1].Next;
    if (offset != -1) {
        return getAddress(file, static_cast<tCamFileRecord*>(getAddress(file, offset))->Data);
    }
    return 0;
}

// The data of a record in the first file, or else in the second.
void* cOfflineObject::find(const char* name, void** file, void** fallback, int kind)
{
    void* data = 0;
    if (file) {
        data = findRecord(file, name, kind);
    }
    if (!data && fallback) {
        data = findRecord(fallback, name, kind);
    }
    return data;
}

// The data of a record with the suffix in the first file or the second, or else of the one with the name alone.
void* cOfflineObject::findOfNode(const char* name, const char* suffix, void** file, void** fallback, int kind)
{
    void* data = 0;
    if (file) {
        data = findRecordOfNode(file, name, suffix, kind);
    }
    if (!data && fallback) {
        data = findRecordOfNode(fallback, name, suffix, kind);
    }
    if (!data) {
        data = find(name, file, fallback, kind);
    }
    return data;
}
} // namespace ssx::online::ssx1::ride
