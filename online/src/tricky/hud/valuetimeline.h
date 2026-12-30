// Copied from SSX Tricky's decomp (render/valuetimeline.h, without the trails): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD_VALUETIMELINE_H
#define HUD_VALUETIMELINE_H

namespace ssx::online::tricky::hud {

// How a value changes over time (our names).
enum eValueTimelineType {
    TIMELINE_UP = 0,
    TIMELINE_DOWN = 1,
    TIMELINE_WAVE = 2, // a sine wave
    TIMELINE_LINE = 3, // from one value to the other, then stays
};

// Descriptive name: one value that changes over time.
class cValueTimeline {
public:
    cValueTimeline();
    ~cValueTimeline();
    // Descriptive name: Advances the counter and tells whether it has reached its end.
    bool update();
    // Descriptive name: Returns the counter's current value.
    float getValue();

    /* 0x00 */ int Id; // -1 when free
    /* 0x04 */ int Start; // the step it starts in
    /* 0x08 */ int Frames; // how often it has been stepped
    /* 0x0C */ int End; // the count it ends at; in thousandths, the second value of the wave and the line
    /* 0x10 */ float Rate; // the frames for one count when above 1, otherwise the counts for a frame are 1 / Rate
    /* 0x14 */ int Count;
    /* 0x18 */ int Base; // the first value, in thousandths for the wave and the line
    /* 0x1C */ eValueTimelineType Type;
};

// Descriptive name.
#define MAX_VALUE_TIMELINES 20

// Descriptive name: values that change over time in steps. A step starts its values and is over when all of them are.
class cValueSequence {
public:
    cValueSequence();
    ~cValueSequence();
    // Descriptive name: Adds a record.
    void addRecord(int id, int start, int rate, int type, int base, int end);
    // Descriptive name: updates the records of the present step.
    void update();
    // Descriptive name: Empties the records.
    void reset();
    // Descriptive name: goes on to the next step once every record of this one is over.
    void advanceStep();
    // Descriptive name: Returns the count of the record with this id.
    int getCount(int id); // 0 if there is none
    // Descriptive name: Returns the value of the record with this id.
    float getValue(int id); // 0 if there is none

    /* 0x000 */ int Step = 0;
    /* 0x004 */ int NumActive; // the records of this step that are not over
    /* 0x008 */ int NumRecords;
    /* 0x00C */ int Finished;
    /* 0x010 */ int LastStep;
    /* 0x014 */ cValueTimeline Records[MAX_VALUE_TIMELINES];
};

} // namespace ssx::online::tricky::hud

#endif /* HUD_VALUETIMELINE_H */
