// Copied from SSX Tricky's decomp (sound/ssxSpeech.h): changed only to run in SSX Online (// ONLINE:).
#ifndef TRICKY_SOUND_SOUND_SSXSPEECH_H
#define TRICKY_SOUND_SOUND_SSXSPEECH_H

#include "bxaudio.h"
#include "speechevents.h"

namespace ssx::online::tricky::sound {
// The announcer's side of the audio front end: each function here turns a game event into a sentence of the speech
// library. The class's header declares only some of these as methods, so the rest take the audio object as an argument.

// A line that is spoken as several sentences: its number, then the numbers of the sentences (-1 queues a pause), ended
// by a zero. Size 0x7C.
// Descriptive name: A line that is spoken as several sentences.
struct tSpokenSequence {
    int Id;
    int Sentences[30];
};

// SSX 3's inlines of cCircBuffer (src/sound/asyncsys.h there; PSP names).
inline bool Empty(const cCircBuffer* buffer)
{
    return buffer->Head == buffer->Tail;
}
inline void Push(cCircBuffer* buffer, int value)
{
    if ((buffer->Head + 1) % buffer->ArraySize != buffer->Tail) {
        buffer->Array[buffer->Head] = value;
        if (++buffer->Head >= buffer->ArraySize) {
            buffer->Head = 0;
        }
    }
}
inline int Peek(const cCircBuffer* buffer)
{
    if (buffer->Head == buffer->Tail) {
        return -1;
    }
    return buffer->Array[buffer->Tail];
}
inline int Pop(cCircBuffer* buffer) // removes and returns the oldest entry, or -1 when empty
{
    if (buffer->Head == buffer->Tail) {
        return -1;
    }
    int oldest = buffer->Array[buffer->Tail];
    if (++buffer->Tail >= buffer->ArraySize) {
        buffer->Tail = 0;
    }
    return oldest;
}

// The dot product of a direction and the first three components of a t4vect.
// Descriptive name: Dot.
inline float Dot(const t3vect& a, const t4vect& b)
{
    return a.Vector.X * b.Vector.X + a.Vector.Y * b.Vector.Y + a.Vector.Z * b.Vector.Z;
}

// The narrator's lines.
void PlayNarratorLines(cBXAudio* audio, int id);
int PopPlayedNarratorLines(cBXAudio* audio);
int IsNarratorPlaying(cBXAudio* audio);
void SayRelations(cBXAudio* audio, cBoarder* rider, int kind);

// Descriptive name: one rider talks to another, if the player is close to both.
void SayToRider(cBXAudio* audio, cBoarder* rider, cBoarder* opponent);

// Descriptive name: How near a camera must be for a rider's speech to be heard.
extern float gRiderHearingRadius; // how near a camera must be for a rider to be heard
// Descriptive name: The bit of the narrator's line for each rank.
extern const int kPlayerRankBits[10];
// Descriptive name: The path of the narrator's script file.
extern const char* kpNarratorScriptFilename; // the narrator's script file

// Whether a line of kind `kind` may be spoken now: random, with chances that depend on how talkative the announcer is.
// Descriptive name: Decides at random whether an announcer line of this kind is said, by its chance at the current
// speech level.
int ShouldSay(cBXAudio* audio, int kind);

// Tell the sound system about a rider (unnamed; the script commands 17 and 18 call them).
// Descriptive name: the sound and the line for a speed boost.
void PlaySpeedBoost(cBXAudio* audio, cBoarder* rider);
// Descriptive name: the sound and the line for a trick boost.
void PlayTrickBoost(cBXAudio* audio, cBoarder* rider);
// Descriptive name: Adds the sample handle of a character script's speech to its queue.
void StoreScriptHandle(int handle); // called when a line ends
// Descriptive name: Requests a character script's speech line, at the rider if there is one.
void SayScriptLine(cBXAudio* audio, cBoarder* rider, int line, int queue);

// Descriptive name: the announcer's line for a multiplier, a time or other points.
void SayScoreEvent(cBXAudio* audio, cBoarder* rider, int type, int value);

// Descriptive name: the announcer's line for a trick done before.
void SayRepeatedTrick(cBXAudio* audio, cBoarder* rider);

// Descriptive name: says the line for an uber trick that is landed.
void SayUberTrick(cBXAudio* audio, cBoarder* rider);

// Descriptive name: the rider's remark for a good reaction, stronger from 0.65 up.
void SayGoodReaction(cBXAudio* audio, cBoarder* rider, float amount);

// Descriptive name: the rider's remark for a bad reaction.
void SayBadReaction(cBXAudio* audio, cBoarder* rider);

// Descriptive name: Frees the breakpoints of the narrator's sentences.
void FreeNarratorBreakpoints(cBXAudio* audio);

// Announces the event and the track.
// Descriptive name: Sends the announcer's speech events for the start of an event, by its type, track and round.
void SayEventStart(cBXAudio* audio);
void SayWaitingIntro(cBXAudio* audio); // ONLINE

// Descriptive name: has the announcer comment that the focused rider was knocked down, by how the two get on.
void SayKnockdown(cBXAudio* audio, cBoarder* rider, cBoarder* opponent);

// Descriptive name: says the line for a rider who is hit by another.
void SayPunch(cBXAudio* audio, cBoarder* rider);

// One rider knocks the other down.
// Descriptive name: Lets one of two riders speak after one hits the other.
void PlayBumpSpeech(cBXAudio* audio, cBoarder* rider, cBoarder* opponent, int hard, int quiet,
                    int talker = -1); // ONLINE: 0 the rider or 1 the opponent has to be the one who speaks

// Descriptive name: a rider's words when bumped.
void SayBumped(cBXAudio* audio, cBoarder* rider, int isSpun);

} // namespace ssx::online::tricky::sound

#endif /* TRICKY_SOUND_SOUND_SSXSPEECH_H */
