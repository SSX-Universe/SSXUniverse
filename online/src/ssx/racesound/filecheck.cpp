// This file is ours.
#include "filecheck.h"

#include "spchpriv.h"

namespace ssx::online::ssx1::sound {
namespace {

const unsigned char* Bytes(const void* data) { return static_cast<const unsigned char*>(data); }

bool ValidSentence(const unsigned char* data, int size, int at)
{
    if (at + 4 > size) {
        return false;
    }
    const int phrases = data[at + 3] >> 2;
    if (at + 4 + phrases > size) {
        return false;
    }
    for (int i = 0; i < phrases; i++) {
        if (at + data[at + 4 + i] * 4 + static_cast<int>(sizeof(VoxPhrase)) > size) {
            // the last phrase of a file ends with the masks that it uses
            const int phrase = at + data[at + 4 + i] * 4;
            const int masks = phrase + 8 <= size ? static_cast<signed char>(data[phrase + 3]) : 4;
            if (phrase + 8 + (masks > 0 && masks <= 4 ? masks : 0) * 4 > size) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

bool ValidSongGraph(const void* data, int size)
{
    if (!data || size < 0x0C) {
        return false;
    }
    const unsigned char* d = Bytes(data);
    const int start = d[5], nodes = d[6], keys = d[7], rows = d[11];
    const int jumps = 0x0C + nodes * 0x1C, offsets = jumps + rows * keys;
    if (nodes == 0 || start >= nodes || offsets + nodes * 4 > size) {
        return false;
    }
    for (int i = 0; i < nodes; i++) {
        const unsigned char* n = d + 0x0C + i * 0x1C;
        if ((rows * keys && n[0] >= rows) || n[1] > 8) {
            return false;
        }
        for (int k = 0; k < n[1]; k++) {
            if (n[4 + k * 3 + 2] >= nodes) {
                return false;
            }
        }
    }
    for (int i = jumps; i < offsets; i++) {
        if (d[i] >= nodes) {
            return false;
        }
    }
    return true;
}

bool ValidEventFile(const void* data, int size)
{
    if (!data || size < 0x10) {
        return false;
    }
    const VoxDat& dat = *static_cast<const VoxDat*>(data);
    if (dat.Format != VOXDAT_FORMAT || 0x10 + dat.count * 2 > size) {
        return false;
    }
    const unsigned char* d = Bytes(data);
    for (int i = 0; i < dat.count; i++) {
        const int at = dat.index[i] * 4;
        if (at + 0x0C > size) {
            return false;
        }
        const VoxEvent& e = *reinterpret_cast<const VoxEvent*>(d + at);
        const int sentences = e.numsentences;
        int end = at + 0x0C + ((sentences * 2 + 3) & ~3);
        if (sentences > 100 || e.numrules < 0 || e.numrules > 8) {
            return false;
        }
        end += (e.numrules * 2 + 3) & ~3;
        if ((e.flags >> VOXEVENT_CONTEXT) & 1) {
            end += (sentences * 2 + 7) & ~3;
        }
        if (end > size) {
            return false;
        }
        if ((e.flags >> VOXEVENT_FOLLOW) & 1) {
            if (end + 2 > size || end + 2 + *reinterpret_cast<const unsigned short*>(d + end) * 2 > size) {
                return false;
            }
        }
        for (int k = 0; k < sentences; k++) {
            if (!ValidSentence(d, size, at + e.index[k] * 4)) {
                return false;
            }
        }
    }
    return true;
}

bool ValidSpeechBank(const void* data, int size)
{
    if (!data || size < 0x0C) {
        return false;
    }
    const VOXBANKHDR& bank = *static_cast<const VOXBANKHDR*>(data);
    const int stride = (bank.flags & VOXBANK_NUMPARMS) + 2;
    int end = 0x0C + bank.width * stride;
    if (end > size) {
        return false;
    }
    for (int i = 0; i < bank.width; i++) {
        const unsigned char* row = Bytes(data) + 0x0C + i * stride;
        if ((row[0] & 0x80) && row[1] >= bank.width) {
            return false;
        }
    }
    if (bank.flags & VOXBANK_CYCLED) {
        end += (bank.width + 7) / 8 + 1;
    }
    if (bank.count) {
        end += bank.count + 1;
    }
    if (bank.limit != 0xFFFF) {
        end += (bank.limit * bank.width + 7) / 8;
    }
    return end <= size;
}

} // namespace ssx::online::ssx1::sound
