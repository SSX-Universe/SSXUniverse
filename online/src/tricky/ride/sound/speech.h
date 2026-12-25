// What the riding asks of the announcers and the riders' voices (sound/ssxSpeech.h). This file is ours: it only notes them.
#ifndef RIDE_SOUND_SPEECH_H
#define RIDE_SOUND_SPEECH_H

#include "riding.h"

namespace ssx::online::tricky::ride {
class cBXAudio;
class cBoarder;

void SayPunch(cBXAudio* audio, cBoarder* rider);
void PlayBumpSpeech(cBXAudio* audio, cBoarder* rider, cBoarder* opponent, int hard, int quiet);
void SayKnockdown(cBXAudio* audio, cBoarder* rider, cBoarder* opponent);
void SayBumped(cBXAudio* audio, cBoarder* rider, int isSpun);
void SayBadReaction(cBXAudio* audio, cBoarder* rider);
void SayGoodReaction(cBXAudio* audio, cBoarder* rider, float amount);
void SayUberTrick(cBXAudio* audio, cBoarder* rider);
void SayRepeatedTrick(cBXAudio* audio, cBoarder* rider);
void SayScoreEvent(cBXAudio* audio, cBoarder* rider, int type, int value);
void SayToRider(cBXAudio* audio, cBoarder* rider, cBoarder* opponent);

} // namespace ssx::online::tricky::ride

#endif /* RIDE_SOUND_SPEECH_H */
