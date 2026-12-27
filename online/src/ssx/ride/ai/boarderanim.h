// Copied from SSX (2000)'s decomp (ai/boarderanim.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_BOARDERANIM_H
#define RIDE1_AI_BOARDERANIM_H

#include "riding.h"
#include "math/eamath.h"
#include "ai/ridersequenceinfo.h"
#include "ai/sequencelist.h"

namespace ssx::online::ssx1::ride {
// The riders' animation players (descriptive file name). SSX Tricky's cBoarderAnim is one object that plays three
// layers of sequences; this game has one player for the body (the rider's member at 0x6CF4) and a second one for the
// hair (0x6CF8, only some riders). The class names are descriptive: cBoarderAnim is taken by ai/ai.h, which has
// Tricky's layout. What a sequence does when it starts, on every update and when it expires is an object with one
// virtual function each, a member of its player.


// Starts the sequence play was asked for and returns the id that now plays (SSX Tricky's startSequence).
class cSequenceStart {
public:
    virtual int start(cBoarderSequence* sequence, cSkelSequenceList* list, int id, int offset, int start,
                      const tRiderSequenceInfo* info) = 0;
    // Descriptive name: sets the sequence up from its description.
    int initSequence(cBoarderSequence* sequence, cSkelSequenceList* list, int id, int offset, int start,
                     const tRiderSequenceInfo* info);
    // Descriptive name: puts the sequence into the list, fading as its flags say.
    int addSequence(cBoarderSequence* sequence, cSkelSequenceList* list, int id, const tRiderSequenceInfo* info,
                    int insert);
};

// Moves a sequence on every update (SSX Tricky's updateRule).
class cSequenceUpdate {
public:
    virtual void update(cBoarderSequence* sequence) = 0;
};

// What follows when a sequence has ended (SSX Tricky's expireRule): returns the id that now plays.
class cSequenceExpire {
public:
    virtual int expire(cBoarderSequence* sequence, cSkelSequenceList* list, int id) = 0;
};

#define SEQUENCE_START(name)                                                                                       \
    class name : public cSequenceStart {                                                                           \
    public:                                                                                                        \
        virtual int start(cBoarderSequence* sequence, cSkelSequenceList* list, int id, int offset, int start,      \
                          const tRiderSequenceInfo* info);                                                         \
    }
#define SEQUENCE_UPDATE(name)                                                                                      \
    class name : public cSequenceUpdate {                                                                          \
    public:                                                                                                        \
        virtual void update(cBoarderSequence* sequence);                                                           \
    }
#define SEQUENCE_EXPIRE(name)                                                                                      \
    class name : public cSequenceExpire {                                                                          \
    public:                                                                                                        \
        virtual int expire(cBoarderSequence* sequence, cSkelSequenceList* list, int id);                           \
    }

// Descriptive names, in the order of the players' members.
SEQUENCE_START(cStartGateStart);       // kAID_G_GATESTART
SEQUENCE_START(cStartCruise);      // kAID_RL_BASECYCLEFAST
SEQUENCE_START(cStartFromFrame);   // kAID_GateLaunch: keeps the current frame
SEQUENCE_START(cStartRandomOf3);   // kAID_L_ATOMIC
SEQUENCE_START(cStartRandom3By2);  // kAID_R_PUSHTS and kAID_R_ELBOWHS
SEQUENCE_START(cStartRandom2By3);  // kAID_R_BOBBLESM to kAID_R_BOBBLEL
SEQUENCE_START(cStartRandomOf5);   // kAID_Cheer
SEQUENCE_START(cStartByBoard);     // kAID_RS_FAKIE
SEQUENCE_START(cStartPlain);       // every other one
SEQUENCE_START(cStartHair);        // the hair player's

// Named after SSX Tricky's update functions where this one mixes by the same thing.
SEQUENCE_UPDATE(cUpdateAirCycle);
SEQUENCE_UPDATE(cUpdateAirAdjust);
SEQUENCE_UPDATE(cUpdateSwitch);
SEQUENCE_UPDATE(cUpdateHoldMark);
SEQUENCE_UPDATE(cUpdateGateRock);
SEQUENCE_UPDATE(cUpdateCrouch);
SEQUENCE_UPDATE(cUpdatePrewind);
SEQUENCE_UPDATE(cUpdateRail);
SEQUENCE_UPDATE(cUpdateNone);
SEQUENCE_UPDATE(cUpdateTakeoff);
SEQUENCE_UPDATE(cUpdateTurn);       // of the usual boards
SEQUENCE_UPDATE(cUpdateTurnAlpine); // of the alpine board
SEQUENCE_UPDATE(cUpdateNoneAlpine);

SEQUENCE_EXPIRE(cExpireIntoFakieCruise);
SEQUENCE_EXPIRE(cExpireIntoGateBreathe);
SEQUENCE_EXPIRE(cExpireIntoGateReady);
SEQUENCE_EXPIRE(cExpireIntoGate2Base);
SEQUENCE_EXPIRE(cExpireIntoCruiseReset); // clears the lean, brake and crouch
SEQUENCE_EXPIRE(cExpireIntoJump2Go);
SEQUENCE_EXPIRE(cExpireIntoSpinCycle);
SEQUENCE_EXPIRE(cExpireIntoAir);
SEQUENCE_EXPIRE(cExpireUber);
SEQUENCE_EXPIRE(cExpireFade);
SEQUENCE_EXPIRE(cExpireIntoCruiseByBoard);
SEQUENCE_EXPIRE(cExpireIntoCrunchCycle);
SEQUENCE_EXPIRE(cExpireIntoFallingCycle);
SEQUENCE_EXPIRE(cExpireNop); // SSX Tricky's onExpireNOP

// A player of animation sequences: the list of what plays, and what a sequence started by id is given.
class cAnimPlayer {
public:
    cAnimPlayer() { cAnimPlayer::reset(); }

    // Gives a sequence its update and expire handlers, by its id.
    virtual void setHandlers(cBoarderSequence* sequence) = 0;
    virtual void reset();

    // Descriptive name: gives the player to its rider and empties it.
    void setRider(cBoarder* rider)
    {
        cSkelSequenceList* list = &List;
        list->Rider = rider;
        list->Player = this;
        Rider = rider;
        reset();
    }

    cBoarderSequence* newSequence();
    void updateAnimation(float timeWarp);
    void expireAnimation();
    void setupAnimation(); // poses the rider's model
    cBoarderSequence* getClipState(int id);
    int getClipCode(); // the player's clip code for the current id and the board
    float getClipProgress();
    int isAtClipStart();
    int isGrabReached();
    int isClipFinished(); // whether the clip has ended
    int isCurrentAnimEventSet(int point); // a tClipPoint
    int isCurrentAnimEventJustSet(int point);
    void stopAll();
    void changeHeadingOffset(float value); // passed on to the list
    void clearHoldFrame(int value);
    void changeListHeadingOffset(float value);
    void setHeadingOffset(float angle) { HeadingOffset = minradian(angle); } // descriptive name

    int isCurrentAnimEvent14JustSet();
    int isCurrentAnimEvent14Set();
    int isCurrentAnimEvent13JustSet();
    int isCurrentAnimEvent13Set();
    int isCurrentAnimEvent12JustSet();
    int isCurrentAnimEvent12Set();
    int isCurrentAnimEvent11JustSet();
    int isCurrentAnimEvent11Set();
    int isCurrentAnimEvent10JustSet();
    int isCurrentAnimEvent10Set();
    int isCurrentAnimEvent9JustSet();
    int isCurrentAnimEvent9Set();
    int isCurrentAnimEvent8JustSet();
    int isCurrentAnimEvent8Set();
    int isCurrentAnimEvent7JustSet();
    int isCurrentAnimEvent7Set();
    int isCurrentAnimEvent6JustSet();
    int isCurrentAnimEvent6Set();
    int isCurrentAnimEvent5JustSet();
    int isCurrentAnimEvent5Set();
    int isCurrentAnimEvent4JustSet();
    int isCurrentAnimEvent4Set();
    int isCurrentAnimEvent3JustSet();
    int isCurrentAnimEvent3Set();
    int isCurrentAnimEvent2JustSet();
    int isCurrentAnimEvent2Set();
    int isCurrentAnimEvent1JustSet();
    int isCurrentAnimEvent1Set();
    int isCurrentAnimEvent0JustSet();
    int isCurrentAnimEvent0Set();
    bool isCurrentAnimCategory19();
    bool isCurrentAnimCategory18();
    bool isCurrentAnimCategory17();
    bool isCurrentAnimCategory16();
    bool isCurrentAnimCategory15();
    bool isCurrentAnimCategory14();
    bool isCurrentAnimCategory13();
    bool isCurrentAnimCategory12();
    bool isCurrentAnimCategory11();
    bool isCurrentAnimCategory10();
    bool isCurrentAnimCategory9();
    bool isCurrentAnimCategory8();
    bool isCurrentAnimCategory7();
    bool isCurrentAnimCategory6();
    bool isCurrentAnimCategory5();
    bool isCurrentAnimCategory4();
    bool isCurrentAnimCategory3();
    bool isCurrentAnimCategory2();
    bool isCurrentAnimCategory1();
    bool isCurrentAnimCategory0();

    /* 0x000 */ int StateSize; // the replay keeps the first 0x1C bytes
    /* 0x004 */ int StateMarker;
    /* 0x008 */ int CurrentAnimID;
    /* 0x00C */ tBool IsFlipped;
    /* 0x010 */ float FrameRateFactor;
    /* 0x014 */ unsigned int GraftingMask; // the joints a new sequence plays on, -1 for all
    /* 0x018 */ float HeadingOffset;
    /* 0x01C */ cBoarder* Rider; // the cBoarder
    /* 0x020 */ cSkelSequenceList List;
    // The vtable pointer is at 0x3D4.
};

// The body's player: the class of SSX Tricky's cBoarderAnim. Two classes derive from it, by the board's kind.
class cRiderAnim : public cAnimPlayer {
public:
    cRiderAnim();
    int play(int id, int offset, int start); // returns the id that now plays, kAID_None for none; start is a tClipPoint
    virtual void setHandlers(cBoarderSequence* sequence);
    virtual void reset();
    void playRailDismount();
    void playPrewind();
    void playPrewindRelease();
    void playSpinExit();
    void playTweak();
    virtual cSequenceUpdate* getTurnUpdate() = 0;
    virtual cSequenceUpdate* getTurnUpdate2() = 0;

    cSequenceUpdate* getUpdateTakeoff();
    cSequenceUpdate* getUpdateNone();
    cSequenceUpdate* getUpdateRail();
    cSequenceUpdate* getUpdatePrewind();
    cSequenceUpdate* getUpdateCrouch();
    cSequenceUpdate* getUpdateGateRock();
    cSequenceUpdate* getUpdateHoldMark();
    cSequenceUpdate* getUpdateSwitch();
    cSequenceUpdate* getUpdateAirAdjust();
    cSequenceUpdate* getUpdateAirCycle();

    /* 0x3D8 */ cStartGateStart StartGateStart;
    /* 0x3DC */ cStartCruise StartCruise;
    /* 0x3E0 */ cStartFromFrame StartFromFrame;
    /* 0x3E4 */ cStartRandomOf3 StartRandomOf3;
    /* 0x3E8 */ cStartRandom3By2 StartRandom3By2;
    /* 0x3EC */ cStartRandom2By3 StartRandom2By3;
    /* 0x3F0 */ cStartRandomOf5 StartRandomOf5;
    /* 0x3F4 */ cStartByBoard StartByBoard;
    /* 0x3F8 */ cStartPlain StartPlain;
    /* 0x3FC */ cUpdateAirCycle UpdateAirCycle;
    /* 0x400 */ cUpdateAirAdjust UpdateAirAdjust;
    /* 0x404 */ cUpdateSwitch UpdateSwitch;
    /* 0x408 */ cUpdateHoldMark UpdateHoldMark;
    /* 0x40C */ cUpdateGateRock UpdateGateRock;
    /* 0x410 */ cUpdateCrouch UpdateCrouch;
    /* 0x414 */ cUpdatePrewind UpdatePrewind;
    /* 0x418 */ cUpdateRail UpdateRail;
    /* 0x41C */ cUpdateNone UpdateNone;
    /* 0x420 */ cUpdateTakeoff UpdateTakeoff;
    /* 0x424 */ cExpireIntoFakieCruise ExpireIntoFakieCruise;
    /* 0x428 */ cExpireIntoGateBreathe ExpireIntoGateBreathe;
    /* 0x42C */ cExpireIntoGateReady ExpireIntoGateReady;
    /* 0x430 */ cExpireIntoGate2Base ExpireIntoGate2Base;
    /* 0x434 */ cExpireIntoCruiseReset ExpireIntoCruiseReset;
    /* 0x438 */ cExpireIntoJump2Go ExpireIntoJump2Go;
    /* 0x43C */ cExpireIntoSpinCycle ExpireIntoSpinCycle;
    /* 0x440 */ cExpireIntoAir ExpireIntoAir;
    /* 0x444 */ cExpireUber ExpireUber;
    /* 0x448 */ cExpireFade ExpireFade;
    /* 0x44C */ cExpireIntoCruiseByBoard ExpireIntoCruiseByBoard;
    /* 0x450 */ cExpireIntoCrunchCycle ExpireIntoCrunchCycle;
    /* 0x454 */ cExpireIntoFallingCycle ExpireIntoFallingCycle;
    /* 0x458 */ cExpireNop ExpireNop;
};

// The body's player of the usual boards (table at 0x2A86B0).
class cRiderAnimUsual : public cRiderAnim {
public:
    virtual cSequenceUpdate* getTurnUpdate();
    virtual cSequenceUpdate* getTurnUpdate2();

    /* 0x45C */ cUpdateTurn UpdateTurn;
};

// The body's player of the alpine board (table at 0x2A86D8).
class cRiderAnimAlpine : public cRiderAnim {
public:
    virtual cSequenceUpdate* getTurnUpdate();
    virtual cSequenceUpdate* getTurnUpdate2();

    /* 0x45C */ cUpdateTurnAlpine UpdateTurn;
    /* 0x460 */ cUpdateNoneAlpine UpdateTurn2;
};

// The hair's player.
class cHairAnim : public cAnimPlayer {
public:
    cHairAnim(int head);
    virtual void setHandlers(cBoarderSequence* sequence);

    // Each of these starts one of the hair's sequences.
    int startIdle();
    int startBackwardSlow();
    int startForwardSlow();
    int startBackwardFast();
    int startForwardFast();
    int startSideNegative();
    int startSidePositive();
    int startRising();
    int startFalling();
    cSequenceUpdate* getUpdate();

    /* 0x3D8 */ int Style; // a row of kHairClips (descriptive name)
    /* 0x3DC */ cStartHair Start;
    /* 0x3E0 */ cUpdateNone Update;
    /* 0x3E4 */ cExpireNop Expire;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_BOARDERANIM_H */
