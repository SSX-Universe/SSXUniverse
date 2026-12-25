// Copied from SSX Tricky's decomp (ai/boardersequence.cpp): changed only to run in SSX Online (// ONLINE:).
#include "common.h"
#include "bx/core/hashname.h"
#include "ai/boardersequence.h"
#include "ai/boarderanim.h"
#include "ai/skelsequencelist.h"
#include "math/eamath.h"

namespace ssx::online::tricky::game {
// How a track, or a part of one, is stored.
enum tTrackType {
    kTrack_Constant = 0, // a number
    kTrack_Line = 1,     // two numbers
    kTrack_Parabola = 2, // three numbers
    kTrack_Cubic = 3,    // four numbers
    kTrack_Floats = 4,   // a float for each frame
    kTrack_Parts = 5,    // a track made of parts of the other types
    kTrack_Bytes = 6,    // two numbers, base and scale, and a byte for each frame
    kTrack_Shorts = 7    // the same with halfwords
};
enum { kTrackHeaderSize = 2, kTrackNumberSize = 3 };

// What a track starts with, and each part of a kTrack_Parts track. The tracks aren't aligned, so it is put together from
// bytes.
union tTrackHeader {
    unsigned short Value;
    struct {
        unsigned short Type : 4;
        short Length : 12; // in frames; for kTrack_Parts, the number of parts
    } Bits;
    struct {
        unsigned short Byte0 : 8;
        unsigned short Byte1 : 8;
    } Bytes;
};

static inline tTrackHeader fetchHeader(const unsigned char* data)
{
    tTrackHeader header;
    header.Bytes.Byte0 = data[0];
    header.Bytes.Byte1 = data[1];
    return header;
}

float tAnimTrack::getValue(float time)
{
    const unsigned char* data = ps2_ptr_cast<const unsigned char*>(Data);
    tTrackHeader header;
    tTrackHeader part;
    header = fetchHeader(data);
    if (header.Bits.Type != kTrack_Parts) {
        return getSegmentValue(data, time);
    }
    data += kTrackHeaderSize;
    for (signed char i = 0; i < header.Bits.Length; i++) {
        part = fetchHeader(data);
        int frames = part.Bits.Length;
        if (time <= frames - 1) {
            return getSegmentValue(data, time);
        }
        int size = 0;
        switch (part.Bits.Type) {
        case kTrack_Constant:
            size = kTrackHeaderSize + kTrackNumberSize;
            break;
        case kTrack_Line:
            size = kTrackHeaderSize + 2 * kTrackNumberSize;
            break;
        case kTrack_Parabola:
            size = kTrackHeaderSize + 3 * kTrackNumberSize;
            break;
        case kTrack_Cubic:
            size = kTrackHeaderSize + 4 * kTrackNumberSize;
            break;
        case kTrack_Floats:
            size = frames * 4 + kTrackHeaderSize;
            break;
        case kTrack_Bytes:
            size = frames + (kTrackHeaderSize + 2 * kTrackNumberSize);
            break;
        case kTrack_Shorts:
            size = frames * 2 + (kTrackHeaderSize + 2 * kTrackNumberSize);
            break;
        }
        data += size;
        time -= part.Bits.Length - 1; // the last frame of a part is the first of the next
    }
    return 0.0f;
}

// A number of a track. Most are kept in three bytes: the lowest one is left out and taken as 0x80.
union tTrackFloat {
    float Value;
    struct {
        unsigned int Byte0 : 8;
        unsigned int Byte1 : 8;
        unsigned int Byte2 : 8;
        unsigned int Byte3 : 8;
    } Bytes;
};

static inline float fetchFloat24(const unsigned char* data)
{
    tTrackFloat number;
    number.Bytes.Byte0 = 0x80;
    number.Bytes.Byte1 = data[0];
    number.Bytes.Byte2 = data[1];
    number.Bytes.Byte3 = data[2];
    return number.Value;
}

static inline float fetchFloat(const unsigned char* data)
{
    tTrackFloat number;
    number.Bytes.Byte0 = data[0];
    number.Bytes.Byte1 = data[1];
    number.Bytes.Byte2 = data[2];
    number.Bytes.Byte3 = data[3];
    return number.Value;
}

union tTrackShort {
    unsigned short Value;
    struct {
        unsigned short Byte0 : 8;
        unsigned short Byte1 : 8;
    } Bytes;
};

// The value at a time: that of a polynomial, or one between two values of a table. Partial: see
// doc/problematic_functions.md.
float tAnimTrack::getSegmentValue(const unsigned char* data, float time)
{
    int type = fetchHeader(data).Bits.Type;
    float value = 0.0f;
    data += kTrackHeaderSize;
    switch (type) {
    case kTrack_Constant:
        value = fetchFloat24(data);
        break;
    case kTrack_Line: {
        float a = fetchFloat24(data);
        data += kTrackNumberSize;
        float b = fetchFloat24(data);
        value = time * a + b;
        break;
    }
    case kTrack_Parabola: {
        float a = fetchFloat24(data);
        data += kTrackNumberSize;
        float b = fetchFloat24(data);
        data += kTrackNumberSize;
        float c = fetchFloat24(data);
        value = time * (time * a + b) + c;
        break;
    }
    case kTrack_Cubic: {
        float a = fetchFloat24(data);
        data += kTrackNumberSize;
        float b = fetchFloat24(data);
        data += kTrackNumberSize;
        float c = fetchFloat24(data);
        data += kTrackNumberSize;
        float d = fetchFloat24(data);
        value = time * (time * (time * a + b) + c) + d;
        break;
    }
    case kTrack_Bytes: {
        int index = static_cast<int>(time);
        float fraction = time - index;
        float base = fetchFloat24(data);
        data += kTrackNumberSize;
        float scale = fetchFloat24(data);
        data += kTrackNumberSize;
        const unsigned char* values = data + index;
        float first = values[0];
        if (fraction == 0.0f) {
            value = first * scale + base;
        } else {
            value = (first + fraction * (values[1] - first)) * scale + base;
        }
        break;
    }
    case kTrack_Shorts: {
        int index = static_cast<int>(time);
        float fraction = time - index;
        float base = fetchFloat24(data);
        data += kTrackNumberSize;
        float scale = fetchFloat24(data);
        data += kTrackNumberSize;
        data += index * 2;
        tTrackShort number;
        number.Bytes.Byte0 = data[0];
        number.Bytes.Byte1 = data[1];
        float first = number.Value;
        data += 2;
        if (fraction == 0.0f) {
            value = first * scale + base;
        } else {
            value = (first + fraction * ((data[0] | (data[1] << 8)) - first)) * scale + base;
        }
        break;
    }
    case kTrack_Floats: {
        int index = static_cast<int>(time);
        float fraction = time - index;
        data += index * 4;
        float first = fetchFloat(data);
        data += 4;
        if (fraction == 0.0f) {
            value = first;
        } else {
            value = first + fraction * (fetchFloat(data) - first);
        }
        break;
    }
    }
    return value;
}

tSequenceAnim* tAnimBankEntry::createAnim(int anim)
{
    tSequenceAnim* result = new tSequenceAnim;
    result->setData(&Records[anim], TrackOffsets, TrackData);
    return result;
}

void tAnimBankEntry::setData(char* data)
{
    Header = ps2_ptr_cast<tAnimFileHeader*>(data);
    Records = ps2_ptr_cast<tSequenceFrames*>(Header + 1);
    TrackOffsets = data + Header->TrackOffsets;
    TrackData = data + Header->TrackData;
}

tAnimKey cAnimBankMan::getKey(const char* name)
{
    int hash = static_cast<int>(bxStringHash(name));
    for (short i = 0; Entry.Header && i < Entry.Header->Count; i++) {
        if (Entry.Records[i].NameHash == hash) {
            return { 0, static_cast<unsigned short>(i) };
        }
    }
    return kAnimIDInvalid;
}

tSequenceAnim* cAnimBankMan::createAnim(tAnimKey key)
{
    tSequenceAnim* anim = Entry.createAnim(key.Anim);
    anim->BankIndex = key.Bank;
    anim->AnimIndex = key.Anim;
    int count = anim->Frames->ChildCount;
    for (int i = 0; i < count; i++) {
        tSequenceAnim* child = Entry.createAnim(key.Anim + i + 1);
        anim->Children[i] = child;
        child->AnimIndex = key.Anim + i + 1;
        child->BankIndex = key.Bank;
    }
    return anim;
}

tSequenceAnim::tSequenceAnim()
{
    char** track = Tracks;
    for (int i = 127; i != -1; i--) {
        *track++ = 0;
    }
    Frames = 0;
    BankIndex = 0;
    AnimIndex = 0;
    memset(Children, 0, sizeof(Children));
}

void tSequenceAnim::setData(tSequenceFrames* frames, char* trackOffsets, char* trackData)
{
    Frames = frames;
    if (frames->ChildCount) {
        TrackOffsets = 0;
        TrackData = 0;
    } else {
        TrackOffsets = trackOffsets;
        TrackData = trackData;
    }
}

void tSequenceAnim::setupTracks(const tAnimJoint* joints, int count)
{
    if (TrackOffsets && TrackData) {
        int track = 0;
        int* offsets = ps2_ptr_cast<int*>(TrackOffsets) + Frames->FirstTrack;
        for (int i = 0; i < count; i++) {
            JointTracks[i] = track;
            if (!joints) {
                // Not Tracks[track]: the code adds the index before the array's address.
                *(Tracks + track) = TrackData + *offsets;
                track++;
                offsets++;
            } else {
                int flags = joints[i].Flags;
                // Three tracks each, for X, Y and Z.
                if (flags & kJoint_PositionTracks) {
                    *(Tracks + track) = TrackData + *offsets;
                    track++;
                    offsets++;
                    *(Tracks + track) = TrackData + *offsets;
                    track++;
                    offsets++;
                    *(Tracks + track) = TrackData + *offsets;
                    track++;
                    offsets++;
                }
                if (flags & kJoint_AngleTracks) {
                    *(Tracks + track) = TrackData + *offsets;
                    track++;
                    offsets++;
                    *(Tracks + track) = TrackData + *offsets;
                    track++;
                    offsets++;
                    *(Tracks + track) = TrackData + *offsets;
                    track++;
                    offsets++;
                }
            }
        }
        TrackOffsets = 0;
        TrackData = 0;
    }
}

void tSequenceAnim::destroy()
{
    if (Frames) {
        for (unsigned int i = 0; i < Frames->ChildCount; i++) {
            if (Children[i]) {
                Children[i]->destroy();
            }
        }
    }
    delete this;
}

cBoarderSequence::cBoarderSequence()
{
    reset();
}

void cBoarderSequence::reset()
{
    memset(Animations, 0, sizeof(Animations));
    memset(Keys, 0xFFFFFFFF, sizeof(Keys));
    clear();
}

void cBoarderSequence::setAnim(int index, tSequenceAnim* anim)
{
    Animations[index] = anim;
}

void cBoarderSequence::setAnimID(int index, tAnimKey key, cAnimBankMan& banks)
{
    if (Keys[index] == key) {
        return;
    }
    Keys[index] = key;
    if (Animations[index]) {
        Animations[index]->destroy();
    }
    Animations[index] = banks.createAnim(key);
    HoldFrame = -1;
}

void cBoarderSequence::fadeOut(int frames)
{
    float speed = EA::Math::fAbs(FrameRateFactor);
    if (!IsLooping) {
        if (FrameRateFactor < 0.0f) {
            HoldFrame = 0;
        } else {
            HoldFrame = Animations[0]->Frames->Count - 1;
        }
    }
    // Below 0: in the frames that are left.
    if (frames < 0) {
        frames = Animations[0]->Frames->Count - 1 - static_cast<int>(Frames[0]);
        if (frames <= 0) {
            frames = 1;
        }
    }
    FadeSpeed = speed * -30.0f / (frames * 60);
}

void cBoarderSequence::fadeIn(int frames)
{
    FadeSpeed = (1.0f - Weight) * (EA::Math::fAbs(FrameRateFactor) * 30.0f / (frames * 60));
}

float cBoarderSequence::getProgress()
{
    float last = Animations[0]->Frames->Count - 1;
    float frame = Frames[0];
    if (last == 0.0f) {
        last = 1.0f;
    }
    if (FrameRateFactor < 0.0f) {
        return (last - frame) / last;
    }
    return frame / last;
}

void cBoarderSequence::clear()
{
    GraftingMask = ALL_JOINTS;
    HoldFrame = -1;
    Id = kAID_Invalid;
    IsLooping = 0;
    HasExpired = 0;
    Unknown28 = 0;
    FadeSpeed = 0.0f;
    HeadingOffset = 0.0f;
    Unknown1C = 0;
    Weight = 1.0f;
    FrameRateFactor = 1.0f;
    Previous = 0;
    Next = 0;
    Count = 0;
    FadeOutFrame = 0;
    FadeOutSpeed = 0.0f;
    for (int i = 0; i < 3; i++) {
        Frames[i] = 0.0f;
        Weights[i] = 1.0f;
    }
    IsFlipped = 0;
    HasExpireRule = 0;
    MarksPassed = 0;
    MarksJustPassed = 0;
    SoundsPassed = 0;
    SoundsJustPassed = 0;
    for (int i = 0; i < 3; i++) {
        if (Animations[i]) {
            Animations[i]->destroy();
            Animations[i] = 0;
        }
    }
    memset(Keys, 0xFFFFFFFF, sizeof(Keys));
}

void cBoarderSequence::destroy()
{
    clear();
    delete this;
}

void cBoarderSequence::updateFrames(float delta)
{
    if (IsLooping && hasEnded()) {
        for (int i = 0; i < Count; i++) {
            Frames[i] = 0.0f;
        }
        return;
    }
    int count = Count;
    int loop = IsLooping;
    MarksPassed = 0;
    MarksJustPassed = 0;
    SoundsPassed = 0;
    SoundsJustPassed = 0;
    for (int i = 0; i < count; i++) {
        float before = Frames[i];
        float step = delta * FrameRateFactor * 30.0f / 60.0f;
        float after = before + step;
        Frames[i] = after;
        // Which marks and sounds of the animation were passed so far, and which in this step?
        float low = before < after ? before : after;
        float high = after < before ? before : after;
        for (int j = 0; j < 4; j++) {
            int frame = Animations[i]->Frames->Marks[j];
            if (frame != tSequenceFrames::kNone) {
                float mark = frame;
                if (mark < high) {
                    MarksPassed |= 1 << j;
                    if (mark >= low) {
                        MarksJustPassed |= 1 << j;
                    }
                }
            }
        }
        for (int j = 0; j < 4; j++) {
            int frame = Animations[i]->Frames->SoundFrames[j];
            if (frame != tSequenceFrames::kNone) {
                float sound = frame;
                if (sound < high) {
                    SoundsPassed |= 1 << j;
                    if (sound >= low) {
                        SoundsJustPassed |= 1 << j;
                    }
                }
            }
        }
        // Stop at the frame to hold and at the end, or at the start when it runs backwards.
        if (step > 0.0f) {
            if (HoldFrame != -1 && Frames[i] > HoldFrame) {
                Frames[i] = HoldFrame;
            }
            float end = Animations[i]->Frames->Count - 1;
            if (Frames[i] > end) {
                Frames[i] = end;
                if (before >= end && !loop) {
                    HasExpired = 1;
                }
            }
        } else {
            if (HoldFrame != -1 && Frames[i] < HoldFrame) {
                Frames[i] = HoldFrame;
            }
            if (Frames[i] < 0.0f) {
                Frames[i] = 0.0f;
                if (before <= 0.0f && !loop) {
                    HasExpired = 1;
                }
            }
        }
    }
}

void cBoarderSequence::setFadeOutFrame(int frames)
{
    if (!frames) {
        FadeOutFrame = 0xFFFFFFF; // never
        FadeOutSpeed = -1.0f;
    } else {
        FadeOutFrame = Animations[0]->Frames->Count - 1 - frames;
        FadeOutSpeed = EA::Math::fAbs(FrameRateFactor) * -30.0f / (frames * 60.0f);
    }
}

void cBoarderSequence::update()
{
    if (static_cast<int>(Frames[0]) >= FadeOutFrame) {
        FadeSpeed = FadeOutSpeed;
    }
    cSkelSequence::update();
}

void tSkelSequenceList::fadeOutAll(int frames)
{
    cSkelSequence* end = &Tail;
    for (cSkelSequence* node = Head.Next; node != end; node = node->Next) {
        static_cast<cBoarderSequence*>(node)->fadeOut(frames);
    }
}

void tSkelSequenceList::changeHeadingOffset(float delta)
{
    for (cSkelSequence* node = Head.Next; node != &Tail; node = node->Next) {
        node->HeadingOffset += delta;
    }
}

void tSkelSequenceList::setIsFlipped(bool isFlipped)
{
    for (cSkelSequence* node = Head.Next; node != &Tail; node = node->Next) {
        static_cast<cBoarderSequence*>(node)->IsFlipped = isFlipped;
    }
}

cBoarderSequence* tSkelSequenceList::getSequence(int id)
{
    for (cSkelSequence* node = Head.Next; node != &Tail; node = node->Next) {
        cBoarderSequence* sequence = static_cast<cBoarderSequence*>(node);
        if (sequence->Id == id) {
            return sequence;
        }
    }
    return 0;
}

cBoarderSequence* tSkelSequenceList::newSequence()
{
    return new cBoarderSequence();
}

void tSkelSequenceList::clearExpireRules()
{
    for (cSkelSequence* node = Head.Next; node != &Tail; node = node->Next) {
        static_cast<cBoarderSequence*>(node)->HasExpireRule = 0;
    }
}

} // namespace ssx::online::tricky::game
