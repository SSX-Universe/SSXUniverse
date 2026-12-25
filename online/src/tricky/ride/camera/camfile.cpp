// Copied from SSX Tricky's decomp (camera/camfile.cpp): changed only to run in SSX Online (// ONLINE:).
#include "riding.h"
#include "outside.h"
#include "camera/camfile.h"
#include <string.h>

namespace ssx::online::tricky::ride {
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

void* getAddress(void** file, int offset)
{
    return static_cast<char*>(*file) + offset;
}

int findNodeByOtherHash(void** file, int offset, const char* name, int hash)
{
    tCamFileNode* node = static_cast<tCamFileNode*>(getAddress(file, offset));
    if (node->Left != -1) {
        int found = findNodeByOtherHash(file, node->Left, name, hash);
        if (found != -1) {
            return found;
        }
    }
    if (node->Right != -1) {
        int found = findNodeByOtherHash(file, node->Right, name, hash);
        if (found != -1) {
            return found;
        }
    }
    if (node->OtherHash == hash) {
        return offset;
    }
    return -1;
}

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
    if (node->Hash == hash && strcmp(node->Name, name) == 0) {
        return offset;
    }
    return -1;
}

int findByOtherHash(void** file, const char* name)
{
    int root = static_cast<tCamFileHeader*>(*file)->Root;
    if (root != -1) {
        return findNodeByOtherHash(file, root, name, getHash(name, 0));
    }
    return -1;
}

int findByName(void** file, const char* name)
{
    int root = static_cast<tCamFileHeader*>(*file)->Root;
    if (root != -1) {
        return findNode(file, root, name, getHash(name, 0));
    }
    return -1;
}

void* findRecord(void** file, const char* name, int kind)
{
    if (*file == 0) {
        return 0;
    }
    int offset = static_cast<tCamFileHeader*>(*file)->First[kind];
    if (offset != -1) {
        int hash = getHash(name, 0);
        do {
            tCamFileRecord* record = static_cast<tCamFileRecord*>(getAddress(file, offset));
            if (record->Hash == hash && strcmp(record->Name, name) == 0) {
                return getAddress(file, record->Data);
            }
            offset = record->Next;
        } while (offset != -1);
    }
    return 0;
}

void* findRecordOfNode(void** file, const char* name, const char* suffix, int kind)
{
    if (*file == 0) {
        return 0;
    }
    int offset = findByName(file, suffix);
    if (offset != -1) {
        offset = static_cast<tCamFileNode*>(getAddress(file, offset))->First;
        if (offset != -1) {
            int hash = getHash(name, 0);
            do {
                tCamFileRecord* record = static_cast<tCamFileRecord*>(getAddress(file, offset));
                if (record->Hash == hash && strcmp(record->Name, name) == 0) {
                    return getAddress(file, record->Data);
                }
                offset = record->NextWithSuffix;
            } while (offset != -1);
        }
    }
    return 0;
}

void* getFirstRecord(void** file, int kind)
{
    if (*file == 0) {
        return 0;
    }
    int offset = static_cast<tCamFileHeader*>(*file)->First[kind];
    if (offset != -1) {
        return getAddress(file, static_cast<tCamFileRecord*>(getAddress(file, offset))->Data);
    }
    return 0;
}

void* getNextRecord(void** file, void* data, int kind)
{
    if (*file == 0) {
        return 0;
    }
    int offset = static_cast<tCamFileRecord*>(data)[-1].Next;
    if (offset != -1) {
        return getAddress(file, static_cast<tCamFileRecord*>(getAddress(file, offset))->Data);
    }
    return 0;
}
} // namespace ssx::online::tricky::ride
