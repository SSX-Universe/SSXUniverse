// Copied from SSX 3 (the decomp's src/lib/spch/spchsamp.c).
#include "lib/spch/spchpriv.h"

int iSPCH_GetSampleSizeData(VOXBANKHDR* s, int index, UnkSpan* out) {
    unsigned char* rec;
    unsigned char* next;
    int n, stride, i, scale, start, count;
    int result = 0;
    int done = 0;
    int end = 0;

    out->start = -1;
    out->length = 0;
    out->n = 0;
    out->ids[0] = 0xFF;
    out->ids[1] = 0xFF;
    out->ids[2] = 0xFF;
    out->ids[3] = 0xFF;
    if (index < s->width) {
        rec = s->rows;
        n = s->flags & 0xF;
        stride = n + 2;
        out->n = n;
        rec += index * stride;
        for (i = 0; i < n; i++) {
            out->ids[i] = rec[i + 2];
        }
        if (rec[0] & 0x80) {
            index = rec[1];
            rec = s->rows;
            rec += index * stride;
        }
        next = rec + stride;
        index++;
        scale = (s->scale + 1) << 8;
        start = (rec[0] << 8) + rec[1];
        start *= scale;
        out->start = start;
        count = s->width;
        while (done == 0) {
            if (index >= count) {
                done = 1;
                end = s->end * scale;
            } else if (next[0] & 0x80) {
                next += stride;
                index++;
            } else {
                done = 1;
                end = (next[0] << 8) + next[1];
                end *= scale;
            }
        }
        out->length = end - start;
        result = 1;
    }
    return result;
}

typedef struct Func003DB978Obj {
    /* 0x0 */ int unk0;
    /* 0x4 */ int unk4;
    /* 0x8 */ int unk8;
    /* 0xC */ unsigned char unkC;
    /* 0xD */ unsigned char unkD;
    /* 0xE */ unsigned char unkE;
    /* 0xF */ unsigned char unkF;
} Func003DB978Obj;

void iSPCH_InitSampleRequest(Func003DB978Obj* obj) {
    obj->unk4 = -1;
    obj->unk0 = 0;
    obj->unk8 = 0;
    obj->unkC = 0xFF;
    obj->unkD = 0xFF;
    obj->unkE = 0xFF;
    obj->unkF = 0xFF;
}

unsigned int SPCHEXT_gettick(void) {
    unsigned int result = 0;

    if (gExtVecs.spchGetTick != 0) { /* PORT: the struct's field (was [2] of an int array) */
        result = ((unsigned int (*)(void))gExtVecs.spchGetTick)();
    }
    return result;
}
