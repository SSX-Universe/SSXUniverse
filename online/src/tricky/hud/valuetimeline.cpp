// Copied from SSX Tricky's decomp (render/valuetimeline.cpp, without the trails): changed only to run in SSX Online (// ONLINE:).
#include "hudworld.h"
#include "valuetimeline.h"

namespace ssx::online::tricky::hud {

cValueTimeline::cValueTimeline()
{
}

cValueTimeline::~cValueTimeline()
{
}

bool cValueTimeline::update()
{
    int count = 0;
    Frames++;
    if (Rate > 1.0f) {
        count = Frames % static_cast<int>(Rate) == 0;
    } else if (Rate > 0.0f) {
        count = static_cast<int>(1.0f / Rate);
    }
    if (Type == TIMELINE_WAVE || Type == TIMELINE_LINE) {
        count = 1;
    }
    for (int i = 0; i < count; i++) {
        Count++;
    }
    return Count >= End;
}

float cValueTimeline::getValue()
{
    switch (Type) {
    case TIMELINE_UP:
        return static_cast<float>(Base + Count);
    case TIMELINE_DOWN:
        return static_cast<float>(Base - Count);
    case TIMELINE_WAVE: {
        float end = static_cast<float>(End) / 1000.0f;
        float base = static_cast<float>(Base) / 1000.0f;
        float wave = fSin(static_cast<float>(Count) / Rate * 6.28318f);
        float middle = (end + base) * 0.5f;
        float level = middle + wave * (end - middle);
        if (Count == 0) {
            return 0.0f;
        }
        return level;
    }
    case TIMELINE_LINE: {
        float end = static_cast<float>(End) / 1000.0f;
        float base = static_cast<float>(Base) / 1000.0f;
        float range = end - base;
        float part = static_cast<float>(Count) / Rate;
        if (static_cast<float>(Count) > Rate) {
            part = 1.0f;
        }
        return base + range * part;
    }
    }
    return 0.0f;
}

cValueSequence::cValueSequence()
{
    reset();
}

cValueSequence::~cValueSequence()
{
}

void cValueSequence::addRecord(int id, int start, int rate, int type, int base, int end)
{
    if (NumRecords >= MAX_VALUE_TIMELINES) { // ONLINE: retail counts on its own callers
        return;
    }
    Finished = 0;
    Records[NumRecords].Id = id;
    Records[NumRecords].Start = start;
    Records[NumRecords].Base = base;
    Records[NumRecords].End = end;
    Records[NumRecords].Rate = static_cast<float>(rate);
    Records[NumRecords].Type = static_cast<eValueTimelineType>(type);
    if (LastStep < Records[NumRecords].Start) {
        LastStep = Records[NumRecords].Start;
    }
    NumRecords++;
}

void cValueSequence::reset()
{
    Finished = 1;
    NumRecords = 0;
    Step = 0;
    LastStep = 0;
    NumActive = 0;
    for (int i = 0; i < MAX_VALUE_TIMELINES; i++) {
        Records[i].Id = -1;
        Records[i].Start = 0;
        Records[i].Frames = 0;
        Records[i].End = 0;
        Records[i].Rate = 0.0f;
        Records[i].Count = 0;
    }
}

void cValueSequence::update()
{
    for (int i = 0; i < NumRecords; i++) {
        if (Records[i].Type == TIMELINE_WAVE) {
            if (Step >= Records[i].Start) {
                Records[i].update();
            }
        } else if (Records[i].Type == TIMELINE_LINE) {
            if (Step >= Records[i].Start) {
                Records[i].update();
            }
        } else if (Records[i].Start == Step) {
            if (Records[i].update()) {
                NumActive--;
            }
        }
    }
    advanceStep();
}

void cValueSequence::advanceStep()
{
    if (NumActive <= 0 && !Finished) { // ONLINE: retail stops for good where two end at once and take it below 0
        NumActive = 0;
        Step++;
        for (int i = 0; i < MAX_VALUE_TIMELINES; i++) {
            if (Records[i].Start == Step && !(Records[i].Type == TIMELINE_WAVE || Records[i].Type == TIMELINE_LINE)) {
                NumActive++;
            }
        }
        if (NumActive == 0 && Step > LastStep) {
            Finished = 1;
        }
    }
}

int cValueSequence::getCount(int id)
{
    for (int i = 0; i < MAX_VALUE_TIMELINES; i++) {
        if (Records[i].Id == id) {
            return Records[i].Count;
        }
    }
    return 0;
}

float cValueSequence::getValue(int id)
{
    for (int i = 0; i < MAX_VALUE_TIMELINES; i++) {
        if (Records[i].Id == id) {
            return Records[i].getValue();
        }
    }
    return 0.0f;
}

} // namespace ssx::online::tricky::hud
