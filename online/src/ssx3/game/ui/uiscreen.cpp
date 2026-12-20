// Copied from SSX 3 (the decomp's src/ui/uiscreen.cpp).
#include "fe/hudworld.h"
#include "ui/uiengine.h"
#include "ui/uithing.h"
#include "ui/uiscreen.h"
#include "ui/uianimation.h"
#include "ui/uiicon.h"
#include "ui/uimenu.h"
#include "ui/uitext.h"
#include "ui/uivector.h"

#include <stdio.h>
#include <string.h>

namespace ssx::online::ssx3::game {

void cUIThread::deleteThread()
{
    removeFromList();
    delete this;
}

cUIScreen::~cUIScreen()
{
    delete[] mppObjectList;
    if (mpBuffer && mAttrScreen.mBufferAlloc) {
        delete[] mpBuffer;
    }
}

// Takes the screen's data, unpacking it into a buffer of its own if it is packed.
void cUIScreen::setData(tUIScreenHeader* pHeader)
{
    // ONLINE: it is unpacked already.
    char* data = reinterpret_cast<char*>(pHeader);
    mAttrScreen.mBufferAlloc = false;
    mpScreenHeader = reinterpret_cast<tUIScreenHeader*>(data);
    mpKeyframeBlock = reinterpret_cast<tUIKeyframeBlock*>(data + mpScreenHeader->mFrameBlockOffset);
    mpObjectBlock = reinterpret_cast<tUIObjectBlock*>(data + mpScreenHeader->mObjectBlockOffset);
}

tUIFrameHeader* cUIScreen::getFrameByIndex(unsigned short frameNumber)
{
    tUIKeyframeBlock* block = mpKeyframeBlock;
    tUIFrameHeader* frame = reinterpret_cast<tUIFrameHeader*>(block + 1);
    for (unsigned int i = 0; i < block->mNumFrames; i++) {
        if (frame->mFrameNumber == frameNumber) {
            return frame;
        }
        frame = reinterpret_cast<tUIFrameHeader*>(reinterpret_cast<char*>(frame) + frame->mByteSize);
    }
    return 0;
}

// Returns the frame number of the keyframe labelled hashname, or 0xFFFF.
unsigned short cUIScreen::getFrameByLabel(unsigned int hashname)
{
    tUIKeyframeBlock* block = mpKeyframeBlock;
    tUIFrameHeader* frame = (tUIFrameHeader*)(block + 1);
    for (unsigned int i = 0; i < block->mNumFrames; i++) {
        if (frame->mHashID == hashname) {
            return frame->mFrameNumber;
        }
        frame = (tUIFrameHeader*)((char*)frame + frame->mByteSize);
    }
    return 0xFFFF;
}

cUIThread* cUIScreen::getPrimaryThread()
{
    cUIThread* thread = static_cast<cUIThread*>(mThreads.first());
    if (thread != 0) {
        for (; !thread->isSentinel(); thread = static_cast<cUIThread*>(thread->next())) {
            if (thread->isPrimary()) {
                return thread;
            }
        }
    }
    return 0;
}

// Restarts the screen's animation at the given frame.
void cUIScreen::jumpToFrame(unsigned short frame)
{
    cUIThread* thread = getPrimaryThread();
    if (thread) {
        thread->deleteThread();
    }
    playFrame(frame, cUIThread::kTHREAD_PRIMARY);
}

// Starts a thread playing from a frame. A new primary thread replaces the old one.
cUIThread* cUIScreen::playFrame(unsigned short frame, cUIThread::tType type)
{
    if (type == cUIThread::kTHREAD_PRIMARY) {
        cUIThread* primary = getPrimaryThread();
        if (primary != 0) {
            primary->deleteThread();
        }
    }
    cUIThread* thread = new cUIThread;
    thread->setFrameIncrement(1);
    thread->setCurrentFrameNumber(frame);
    thread->setLastFrameNumber(0xFFFF);
    thread->setStopFrameNumber(0xFFFF);
    thread->setActive(true);
    thread->setPrimary(type == cUIThread::kTHREAD_PRIMARY);
    mThreads.addToEnd(thread);
    return thread;
}

// Steps the thread towards its stop frame (or on, without one) and runs the packets of the frame it was on.
void cUIScreen::playFrameByThread(cUIThread* thread)
{
    unsigned short frameNumber = thread->getCurrentFrameNumber();
    thread->setLastFrameNumber(thread->getCurrentFrameNumber());
    if (thread->getStopFrameNumber() != 0xFFFF) {
        if (thread->getFrameIncrement() > 0) {
            if (thread->getCurrentFrameNumber() < thread->getStopFrameNumber()) {
                thread->setCurrentFrameNumber(thread->getCurrentFrameNumber() + thread->getFrameIncrement());
            }
        } else if (thread->getFrameIncrement() < 0) {
            if (thread->getCurrentFrameNumber() > thread->getStopFrameNumber()) {
                thread->setCurrentFrameNumber(thread->getCurrentFrameNumber() + thread->getFrameIncrement());
            }
        }
    } else {
        thread->setCurrentFrameNumber(thread->getCurrentFrameNumber() + thread->getFrameIncrement());
    }
    tUIFrameHeader* frame = getFrameByIndex(frameNumber);
    if (frame) {
        tUIKCPBase* packet = reinterpret_cast<tUIKCPBase*>(frame + 1);
        for (unsigned int i = 0; i < frame->mNumKCP; i++) {
            // The packet tags have no names in the PSP build; each is named by its parser.
            switch (packet->mTag) {
            case 0x10:
                parseKeyframePause(frame, packet, thread);
                break;
            case 0x11:
                parseKeyframeJump(frame, packet, thread);
                break;
            case 0x12:
                parseKeyframeSpawn(frame, packet, thread);
                break;
            case 0x20:
                parseObjectAnim(frame, packet, thread);
                break;
            case 0x21:
                parseObjectSetPos(frame, packet, thread);
                break;
            case 0x22:
                parseObjectVisible(frame, packet, thread);
                break;
            case 0x30:
                parseEventTrigger(frame, packet, thread);
                break;
            case 0x31:
                parseEventAudio(frame, packet, thread);
                break;
            case 0x40:
                parseScreenStart(frame, packet, thread);
                break;
            case 0x41:
                parseScreenEnd(frame, packet, thread);
                break;
            case 0x42:
                parseScreenFocusGain(frame, packet, thread);
                break;
            case 0x43:
                parseScreenFocusLose(frame, packet, thread);
                break;
            }
            packet = reinterpret_cast<tUIKCPBase*>(reinterpret_cast<char*>(packet) + packet->mPacketSize);
        }
    }
}

// A pause keyframe stops the thread that reached it.
void cUIScreen::parseKeyframePause(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    pThread->setActive(false);
}

// A jump keyframe sends the thread to the frame with the packet's label.
void cUIScreen::parseKeyframeJump(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    tUIKCPKeyframeJump* jump = static_cast<tUIKCPKeyframeJump*>(pKCP);
    tUIFrameHeader* frame = reinterpret_cast<tUIFrameHeader*>(mpKeyframeBlock + 1);
    for (unsigned int i = 0; i < mpKeyframeBlock->mNumFrames; i++) {
        if (frame->mHashID == jump->mFrameHashName) {
            pThread->setCurrentFrameNumber(frame->mFrameNumber);
            return;
        }
        frame = reinterpret_cast<tUIFrameHeader*>(reinterpret_cast<char*>(frame) + frame->mByteSize);
    }
}

// A spawn keyframe starts a new thread at the frame with the packet's label.
void cUIScreen::parseKeyframeSpawn(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    tUIKCPKeyframeSpawn* spawn = static_cast<tUIKCPKeyframeSpawn*>(pKCP);
    tUIFrameHeader* frame = reinterpret_cast<tUIFrameHeader*>(mpKeyframeBlock + 1);
    for (unsigned int i = 0; i < mpKeyframeBlock->mNumFrames; i++) {
        if (frame->mHashID == spawn->mFrameHashName && mThreads.size() < 64) { // ONLINE: a damaged file could go on for ever
            playFrame(frame->mFrameNumber, cUIThread::kTHREAD_NORMAL);
            return;
        }
        frame = reinterpret_cast<tUIFrameHeader*>(reinterpret_cast<char*>(frame) + frame->mByteSize);
    }
}

// Starts the packet's animation on its object from the keyframe's frame.
void cUIScreen::parseObjectAnim(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    tUIKCPObjectAnim* objectAnim = static_cast<tUIKCPObjectAnim*>(pKCP);
    cUIThing* thing = getObjectByHashName(objectAnim->mObjectHashID);
    if (thing) {
        cUIAnimation* anim = getEngine()->getAnimBank()->getAnimationByHashName(objectAnim->mAnimHashID);
        if (anim) {
            thing->playAnimation(anim, objectAnim->mPlayback, pHeader->mFrameNumber, false);
        }
    }
}

void cUIScreen::parseObjectSetPos(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    tUIKCPObjectSetPos* setPos = static_cast<tUIKCPObjectSetPos*>(pKCP);
    cUIThing* thing = getObjectByHashName(setPos->mObjectHashID);
    if (thing) {
        thing->deleteAnimation();
        thing->setChannelDataKCP(setPos->mNumChannels, reinterpret_cast<short*>(setPos + 1));
    }
}

// Not used on the PS2.
void cUIScreen::parseObjectVisible(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
}

// Not used on the PS2.
void cUIScreen::parseEventAudio(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
}

// Offers the event to the parent state first, then to the game's custom interface.
void cUIScreen::parseEventTrigger(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    tUIKCPEventTrigger* trigger = static_cast<tUIKCPEventTrigger*>(pKCP);
    if (!getParentState()->onScreenEvent(this, trigger->mEvent)) {
        cUICustomInterface* custom = getEngine()->getCustomInterface();
        if (custom) {
            custom->onScreenEvent(this, trigger->mEvent);
        }
    }
}

void cUIScreen::parseScreenFocusGain(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    // PORT: not to a state that is closing. Opening animations give the focus twice, half a second apart, and a press
    // just before the second one had its screen back for a moment: the rewards with nothing listed, and a second press
    // opened the next screen twice.
    if (mpState && mpState->getMode() >= cUIState::kLOSETRANSITION) {
        return;
    }
    if (mpState) {
        mpState->setMode(cUIState::kGAINFOCUS);
    }
}

void cUIScreen::parseScreenFocusLose(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    mRootGroup.setFocus(false);
    if (mpState) {
        mpState->setMode(cUIState::kLOSETRANSITION);
    }
}

// Not used on the PS2.
void cUIScreen::parseScreenStart(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
}

void cUIScreen::parseScreenEnd(tUIFrameHeader* pHeader, tUIKCPBase* pKCP, cUIThread* pThread)
{
    pThread->setActive(false);
    if (mpState) {
        mpState->setMode(cUIState::kLOSEFOCUS);
    }
}

// Makes the screen's objects from its object block (records of varying size), then tells the state about each.
void cUIScreen::createAllObjects()
{
    tUIBaseObject* data = reinterpret_cast<tUIBaseObject*>(mpObjectBlock + 1);
    if (mpObjectBlock->mNumObjects) {
        mppObjectList = new cUIThing*[mpObjectBlock->mNumObjects];
        MEM_fill(mppObjectList, 0, mpObjectBlock->mNumObjects * sizeof(cUIThing*));
    }

    cUIThing** list = mppObjectList;
    for (unsigned int i = 0; i < mpObjectBlock->mNumObjects; i++) {
        cUIThing* thing = createObjectByStruct(data);
        if (thing) {
            *list++ = thing;
            thing->setHashName(data->mHashID);
            rootGroupPushBack(thing);
        }
        data = reinterpret_cast<tUIBaseObject*>(reinterpret_cast<char*>(data) + data->mByteSize);
    }

    for (unsigned int j = 0; j < mpObjectBlock->mNumObjects; j++) {
        if (mppObjectList[j]) {
            getParentState()->onWidgetCreate(mppObjectList[j]);
        }
    }
}

cUIThing* cUIScreen::createObjectByHashName(unsigned int hashname)
{
    char* entry = reinterpret_cast<char*>(mpObjectBlock) + 4;
    for (unsigned int i = 0; i < mpObjectBlock->mNumObjects; i++) {
        tUIBaseObject* data = reinterpret_cast<tUIBaseObject*>(entry);
        if (data->mHashID == hashname) {
            cUIThing* thing = createObjectByStruct(data);
            thing->setHashName(hashname);
            return thing;
        }
        entry += data->mByteSize;
    }
    return 0;
}

// ONLINE: without the kinds that no screen here needs.
// Creates the UI thing a screen-data record describes. Groups, menus and text scrolls take the things their records
// name as children; pairs, progress bars, scroll bars and sliders take theirs as parts.
cUIThing* cUIScreen::createObjectByStruct(tUIBaseObject* pData)
{
    switch (pData->mTag) {
    case 0x11: {
        cUIIcon* icon = new cUIIcon(this, 0);
        icon->setUIData(pData);
        return icon;
    }
    case 0x10: {
        cUIGroup* group = new cUIGroup(this, 0);
        unsigned int* pHash = reinterpret_cast<unsigned int*>(reinterpret_cast<char*>(pData) + 0x24);
        for (unsigned int i = 0; i < *reinterpret_cast<unsigned int*>(reinterpret_cast<char*>(pData) + 0x20); i++) {
            cUIThing* thing = getObjectByHashName(*pHash);
            if (thing) {
                thing->removeFromList();
                thing->setParent(group);
                group->addToEnd(thing);
            }
            pHash++;
        }
        group->setUIData(pData);
        return group;
    }
    case 0x13: {
        cUIMenu* menu = new cUIMenu(this, 0);
        unsigned int* pHash = reinterpret_cast<unsigned int*>(reinterpret_cast<char*>(pData) + 0x24);
        for (unsigned int i = 0; i < *(reinterpret_cast<unsigned char*>(pData) + 0x20); i++) {
            cUIThing* thing = getObjectByHashName(*pHash);
            if (thing) {
                thing->removeFromList();
                thing->setParent(menu);
                menu->addToEnd(thing);
            }
            pHash++;
        }
        menu->setUIData(pData);
        return menu;
    }
    case 0x17: {
        cUIText* text = new cUIText(this, 0);
        text->setUIData(pData);
        return text;
    }
    case 0x18: {
        cUIVector* vector = new cUIVector(this, 0);
        vector->setUIData(pData);
        return vector;
    }
    }
    return 0;
}

bool cUIScreen::onInput(const cUIInput* input)
{
    return mRootGroup.cUIGroup::onInput(input);
}

// Advances the threads whose frame changed, deleting those that finished, then updates the objects at the
// primary thread's frame (or the first thread's, or 0xFFFF when there are none).
void cUIScreen::update()
{
    cUIThread* thread = static_cast<cUIThread*>(mThreads.first());
    if (thread != 0) {
        while (!thread->isSentinel()) {
            cUIThread* next = static_cast<cUIThread*>(thread->next());
            if (thread->getLastFrameNumber() != thread->getCurrentFrameNumber()) {
                playFrameByThread(thread);
                if (!thread->isActive()) {
                    thread->removeFromList();
                    delete thread;
                }
            }
            thread = next;
        }
    }
    unsigned short frame = 0xFFFF;
    cUIThread* primary = getPrimaryThread();
    if (primary != 0) {
        frame = primary->getCurrentFrameNumber();
    } else {
        cUIThread* first = static_cast<cUIThread*>(mThreads.first());
        if (first != 0) {
            frame = first->getCurrentFrameNumber();
        }
    }
    mRootGroup.update(frame);
}

cUIThing* cUIScreen::getObjectByHashName(unsigned int hashname)
{
    if (mppObjectList != 0) {
        for (unsigned int i = 0; i < mpObjectBlock->mNumObjects; i++) {
            cUIThing* object = mppObjectList[i];
            if (object != 0 && object->getHashName() == hashname) {
                return object;
            }
        }
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
