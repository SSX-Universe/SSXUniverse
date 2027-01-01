// What the sound system's copies ask of the rest of the game and of its sound library, by the game's names. This file is
// ours, like ../outside.h: ../../sounds.cpp makes a cSoundWorld for each race, says in it how the rider is after each step
// and puts it into SoundWorld before it calls the copies. What they play goes to its library, over audio::Stage.
#ifndef SOUND_SOUNDWORLD_H
#define SOUND_SOUNDWORLD_H

#include "outside.h"

#include "ai/rider.h"
#include "sound/worldsound.h"
#include <deque>

namespace ssx::online::ssx3::game {

class cSSXAudio;

// (confman/cmaudio.h)
const float kMinFlightTime = 3.99949861f;    // Audio_Music_kMinFlightTime
const float kCharSpeechRadius = 29.99771309f; // Audio_Speech_kCharSpeechRadius

// How the library plays a sound (snd.h).
struct SNDPLAYOPTS {
    signed char vol;
    signed char bend;
    signed char keynum;
    signed char velocity;
    unsigned short azimuth; // 0x10000 all the way round, from straight ahead to the right
    short elevation;
    unsigned short pitchmult; // 0x1000 for as it is
    unsigned short lowpasscutoff;
    unsigned short tempomult; // 0x1000 for as written, of a MIDI song
};
inline void SNDplaysetdef(SNDPLAYOPTS* opts) { *opts = { 127, 64, 60, 127, 0, 0, 0x1000, 0xFFFF, 0x1000 }; } // splysdef.cpp

// The sound library (snd.h), as far as it is asked for here: sounds from banks by handles from 0 on, and a song.
class cSoundLibrary {
public:
    virtual ~cSoundLibrary() {}
    virtual int SNDBANK_play(int bank, int patch, const SNDPLAYOPTS* opts) = 0; // -1 if there is no such sound
    virtual int SNDover(int handle) = 0;
    virtual void SNDstop(int handle) = 0;
    virtual void SNDvol(int handle, int vol) = 0;
    virtual void SNDautovol(int handle, int ticks, int vol) = 0; // over hundredths of a second; -1 ends it
    virtual void SND3dpos(int handle, int azimuth, int elevation) = 0;
    virtual void SNDpitchmult(int handle, int mult) = 0;
    virtual void SNDpitchbend(int handle, int bend) = 0; // 0 to 127, 64 for none
    virtual void SNDrelease(int handle) = 0;             // lets its note go (srelease.cpp)
    // A file of the game's sounds by the game's name of it ("|data\audio\cheer10.eam"), kept as long as the library;
    // null if there is none. size gets its length.
    virtual const char* FILE_load(const char* name, size_t* size) = 0;
    // The file FILE_load gave that starts at data, and its length; null for anything else.
    virtual const char* FILE_data(const char* data, size_t* size) = 0;
    virtual void SNDmastervol(int vol) = 0;
    // The song, by its number in cMusicSys::mSongs.
    virtual void SongStart(int song) = 0;
    virtual void SongEvent(int value) = 0;
    virtual void SongControl(int value) = 0; // 0 to 127
    virtual void SongVolume(int vol) = 0;
    virtual bool SongLoops() = 0; // makes the song's drum loops ready to be played (PATH_loadsubbank)
    virtual void SongLoopVolume(int percent) = 0;
    virtual void SongPause(bool paused) = 0;
    // A bank by its name in the bank folder (the swap bank of the course's sounds, cSSXAudio::LoadTriggerBank).
    // False while it is still being read: ask again.
    virtual bool BANK_LoadNamed(int bank, const char* name) = 0;
    // A section's bank of the course, by its resource id (cSSXAudio::AttachAudioBank), and taking one away.
    virtual bool BANK_LoadCourse(int bank, unsigned int id) = 0;
    virtual void BANK_Forget(int bank) = 0;

    // ---- What the speech system asks for (sound/speechsys.cpp)
    // As FILE_load, with a zeroed margin past its end that the speech library may read and write in: every offset it
    // follows in its event and bank files stays inside it (kSpeechMargin).
    virtual const char* FILE_loadz(const char* name, size_t* size) = 0;
    // Whether [data, data + size) lies in a file FILE_loadz gave, with its margin.
    virtual bool FILE_holds(const void* data, size_t size) = 0;
    // An archive (BIG) that FILE_loadz gave: how many files are in it, and where one is in memory with its name; null
    // past the end or for one that isn't all there.
    virtual int BIG_count(const char* big) = 0;
    virtual const char* BIG_entry(const char* big, int index, const char** name) = 0;
    virtual const char* BIG_locate(const char* big, const char* name) = 0;
    // The speech stream (cStreamSys's, of which speech uses one): each request is a sound of a .dat file in one of the
    // game's archives ("data/audio/speech.big|data\speech\char\Arcade_Uber.dat") at offset, played after the ones
    // before it, as loud as volume (0 to 1). The handle, or -1 if it can't be read.
    virtual int STREAM_queue(const char* name, int offset, float volume, int azimuth) = 0;
    virtual int STREAM_requests() = 0;       // the one that plays and those after it
    virtual bool STREAM_playing() = 0;
    virtual float STREAM_timeremaining() = 0; // of the one that plays, in thousandths of a second
    virtual int STREAM_current() = 0;         // the handle of the one that plays, or -1
    virtual void STREAM_purge() = 0;          // ends them all
    virtual unsigned int TIMER_gettick() = 0; // the race's clock, in thousandths of a second
};
const size_t kSpeechMargin = 640 << 10; // two 16-bit word offsets (256 KB each) and the records past them

// The methods that are handed over to be called later, by name.
enum eSoundCallback {
    kCB_None,
    kCB_HandleWind,
    kCB_HandleChatter,
    kCB_HandleGlide,
    kCB_HandleAIGlide,
    kCB_HandleCarve,
    kCB_HandleWipeoutSlide,
    kCB_HandleWipeoutTumble,
    kCB_Play2DCallback,
    kCB_Play2DCallbackWithPitchMult,
    kCB_TurboUseCheck,
    kCB_HandleAvalanche,
    kCB_UpdateSwellCallback,
    kCB_TryStartRandomSong,
    kCB_MusicRequestCallback,
    kCB_DJIntroCallback,
};

// The avalanches near who is listened to, as the ride has them (visualfx/avalanche.h's tAvalanchePositionalData).
// The library's MIDI player (snd.h; snd/cmn/smidi.cpp), which plays a song's notes on a bank's sounds. Its numbers are
// the library's own: a handle keeps the sequence's slot in five bits (SNDI_midigetseqindex), and a note that finds no
// free partial is left out, as on the PS2.
struct SNDMIDICHAN {
    unsigned int azimuth10 : 10;
    unsigned int vol : 7;
    unsigned int bend : 7;
    int patch : 8;
};
struct SNDSEQINSTANCE {
    unsigned int servertick;
    unsigned int miditick;
    unsigned char* psongpos;
    unsigned char* prepeatpos;
    int seqhandle;
    int progvol;
    int fadepertick;
    int fadetargetvol;
    unsigned short azimuth;
    unsigned short pitchmult;
    unsigned short tempo;
    unsigned char numrepeats;
    unsigned char nextevent;
    signed char status;
    short bhandle;
    short drumbhandle;
    SNDMIDICHAN smc[16]; // MIDI's sixteen channels
    unsigned char* psongend; // ONLINE: where the song's file ends
};
struct SNDMIDIPARTIAL {
    int shandle;
    signed char seqindex;
    signed char channel;
    signed char key;
    signed char velocity;
};
struct SNDMIDISTATE {
    SNDSEQINSTANCE ssi[16];
    SNDMIDIPARTIAL smp[24];
    int lasthandle;
    int lastpartial;
};
int SNDmidiinit();
int SNDmidirestore();
int SNDmidistopall();
void SNDI_midiserver(); // a hundred times a second
int SNDMIDI_play(SNDPLAYOPTS* opts, const char* song, int patch, int unknown);
int SNDMIDI_azimuth(int handle, int azimuth);
int SNDMIDI_pitchmult(int handle, int pitch);
int SNDseqstop(int handle);
int SNDseqstatus(int handle);
int SNDseqvol(int handle, int volume);
int SNDseqautovol(int handle, int fadeTime, int volume);
int SNDseqpause(int handle);
int SNDseqresume(int handle);

struct tAvalancheNear {
    t4Vector m_averagePosition = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    float m_averageScale = 0.0f;
    float m_distance = 999999.0f;
    int m_numNodes = 0;
    int m_isRockAvalanche = 0;
};
typedef eSoundCallback tSndPlayCallback;

// A rider, as far as they can be heard.
struct cSoundRider {
    eMotionState Motion = MS_Static;
    eSurfaceType SurfaceType = eST_Snow_Packed;
    struct {
        t4Vector P = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
    } Orientation;
    t4Vector Velocity = t4Vector(0.0f, 0.0f, 0.0f, 0.0f);
    float AudioSpeed = 0.0f, AudioPressure = 0.0f, AudioEdging = 0.0f, AudioBraking = 0.0f;
    float LastLandSpeed = 0.0f;
    float UberStateSec = 0.0f;
    float BoostBar = 0.0f; // as it is shown (the metrix' HUDfx 6)
    float PostFinishSec = -1.0f;
    int UberState = 0; // eUberState
    struct tAir {
        bool SimDone = false;
        float TotalAirTime = 0.0f, CurAirTime = 0.0f, ApexTime = 0.0f;
        bool isSimDone() const { return SimDone; }
        float getAirTimeLeft() const { return TotalAirTime - CurAirTime; }
    } AirPredictor;
    bool Human = true, Local = true;
    int ViewIndex = 0, RaceRanking = 1, StatLevel = 1;
    int Identity = 10; // a number past the game's ten for others
    bool Guest = false; // speaks with a voice of another game's: what they would say is put into the world's Remarks
    // The sound system's own.
    int LastMotionType[2] = {}, LastSnowType[2] = {};
    int mWipeoutSlideHandle = -1, mWipeoutTumbleHandle = -1, mPortLandHandle = -1;
    bool NeedLift = false; // still to know how long its flight is (cSSXAudio::mNeedLift)
    int PatchSection = -1, SectionID = 0; // the world's section of the ground under them, and its eBESectionID
    float PathHeading = 0.0f; // the way down the course where they are (radians)
    tAvalancheNear AvalancheNear;

    eMotionState getMotionState() const { return Motion; }
    const t4Vector& getPosition() const { return Orientation.P; }
    t4Vector* getPositionPointer() { return &Orientation.P; }
    const t4Vector& getVelocity() const { return Velocity; }
    const tAir* getAirPredictor() const { return &AirPredictor; }
    float getAudioSpeed_0_to_1() const { return AudioSpeed; }
    bool isLocalHuman() const { return Human && Local; }
    bool isComputer() const { return !Human; }
    bool isLocal() const { return Local; }
    bool isPastFinishLine() const { return PostFinishSec >= 0.0f; }
    int getViewIndex() const { return ViewIndex; }
    int AIIndex = 0; // under PORT_MAX_RIDERS
    int getAIIndex() const { return AIIndex; }
    int getIdentity() const { return Identity; }
    int getCheatIdentity() const { return Identity >= 10 && !Guest ? Identity : 0; } // guests have a voice, if not one from here
    int GetWipeoutSlideHandle() const { return mWipeoutSlideHandle; }
    void SetWipeoutSlideHandle(int handle) { mWipeoutSlideHandle = handle; }
};

// The race: this machine's player, whose sounds are heard as the game's local human's, and the others, the first of whom can
// be further players here.
struct cSoundWorld {
    cSoundLibrary* Library = 0;
    cSSXAudio* Audio = 0; // what plays the course's own sounds
    cSoundRider Rider;
    int Watched = 0; // the rider whom the music goes by while the only player here watches somebody, by their number; 0 for the player
    std::deque<cSoundRider> Others; // a deque: the sound system keeps pointers to them
    bool Paused = false;
    cWorldSound WorldSound;          // the places on the course that sound
    cWorldTriggerManager Triggers;   // what they play now (gWorldTriggerManager)
    int State = 0;     // of the game: 4 for riding (kGFSM_Riding)
    int SongGroup = 0; // of the event (cSSXAudio::GetSongGroup)
    int Location = -1; // of the course (eBELocationID), for the announcer
    bool Race = true;     // a race, not an event that goes by points
    bool Freeride = false; // one on this game's own mountain, where the radio is on
    bool DJ = true;       // whether its DJ speaks (mUseDJSpeech)
    bool TalkedOver = false; // the announcer of the course's own game is speaking, so the DJ waits
    int RaceTicks = 0; // sixtieths of a second since the gate
    SNDMIDISTATE Midi = {};       // the MIDI player's (sndms)
    struct tCamera { // its view matrix, from its axes
        t3Vector Right, Up, Forward, P;
        t4Vector operator*(const t4Vector& p) const
        {
            float x = p.x - P.x, y = p.y - P.y, z = p.z - P.z;
            return t4Vector(Right.x * x + Right.y * y + Right.z * z, Up.x * x + Up.y * y + Up.z * z,
                            Forward.x * x + Forward.y * y + Forward.z * z, 1.0f);
        }
    };
    struct tView {
        t4Vector CameraPos = t4Vector(0.0f, 0.0f, 0.0f, 1.0f);
        tCamera CamMat;
    };
    tView Views[kMostViews]; // each player's
    int NumViews = 1;
    bool LeftAndRight = false; // whether the players' halves are, as the game's always are, and not one above the other
    // The azimuth of a player's own sounds, by their view: of four, those with the right half are on the right.
    int SideAzimuth(int view) const { return LeftAndRight ? (view & 1 ? 0x4000 : 0xC000) : 0; }

    // What guests (cSoundRider::Guest) would say: the speech event's id, or kGrunt.
    enum { kGrunt = -1 };
    struct tRemark {
        int Event;
        const cSoundRider* Rider;
    };
    std::vector<tRemark> Remarks;

    int getNumRiders() const { return 1 + static_cast<int>(Others.size()); }
    int getNumPlayers() const { return NumViews; }
    cSoundRider* getRider(int i) { return i <= 0 || i > static_cast<int>(Others.size()) ? &Rider : &Others[static_cast<size_t>(i - 1)]; }
};
extern cSoundWorld* SoundWorld; // the one that is played

} // namespace ssx::online::ssx3::game

#endif /* SOUND_SOUNDWORLD_H */
