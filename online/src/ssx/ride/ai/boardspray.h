// Copied from SSX (2000)'s decomp (ai/boardspray.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE1_AI_BOARDSPRAY_H
#define RIDE1_AI_BOARDSPRAY_H

#include "riding.h"
#include "ai/boarderhandler.h"
#include "math/vector.h"
#include "math/vector2.h"
#include "render/particle.h"

namespace ssx::online::ssx1::ride {
// Descriptive file name: the rider's effects object, whose allocation is called "BoardSpray" (ai/boarderrender),
// and its parts (_Unknown/tu_0012C0E8 and on).

// SSX Tricky's names; only the values this game's code was seen to share.
enum  {
    kMaxStrips = 5,
    kMaxBursts = 30,
    kMaxEmitters = 40,
    kMaxPuffs = 64,
    kMaxPoints = 75,
    kMaxRecords = 100,
};

class cBoarder;
class cBoarderHandler;

// The parts of the rider's effects object below; the names are SSX Tricky's descriptive ones, whose members do the same.
// A puff of snow behind the board. Size 0x70.
struct tSnowPuff {
    /* 0x00 */ float Age; // its age
    /* 0x04 */ t2Vector TexCorners[2]; // the texture corners
    /* 0x20 */ t4Vector Position; // where it started
    /* 0x30 */ t4Vector Direction; // the rider's up: it rises along it as it grows
    /* 0x40 */ int Texture; // the texture, from 24 on
    /* 0x44 */ float MaxAlpha; // the most opaque it gets
    /* 0x48 */ tBoarderRenderVector Colour; // the colour, alpha first
    /* 0x58 */ float FadeInTime; // the age it has faded in at
    /* 0x5C */ float Life; // the age it ends at
    /* 0x60 */ float MinSize; // its smallest size
    /* 0x64 */ float EndSize; // its size at the end
};

class cSnowPuffs {
public:
    cSnowPuffs();
    ~cSnowPuffs();
    void reset(); // empties the ring
    void update(cBoarder* boarder);
    void render();

    /* 0x0000 */ t4Vector LastPosition; // where the last particle was made
    /* 0x0010 */ tSnowPuff Puffs[64];
    /* 0x1C10 */ int NumPuffs; // the particles in use
    /* 0x1C14 */ int OldestPuff; // the oldest one
};

// One place along the wave of snow a carving board throws up. Size 0xA0.
struct tCarvePoint {
    /* 0x00 */ t4Vector Positions[4]; // the points across the trail
    /* 0x40 */ t4Vector Velocities[4]; // their velocities
    /* 0x80 */ tBoarderRenderVector Colour; // the colour, alpha first
    /* 0x90 */ float TexU; // where its texture is along the trail
    /* 0x94 */ float Age; // its age
    /* 0x98 */ char Unknown98[4]; // nothing uses it
    /* 0x9C */ tBool IsEnd;
};

class cCarveSpray {
public:
    cCarveSpray();
    void reset(); // empties the ring
    void update(cBoarder* boarder);
    void render();
    // Adds a particle of about this colour; isEnd: the first of a new trail.
    void addParticle(const tBoarderRenderVector& colour, int isEnd);
    // Lays out the points and velocities of the next particle.
    void placeNewest(const t4Vector& position, const t4Vector& across, const t4Vector& direction,
                       const t4Vector& velocity, float width, float alpha);

    /* 0x0000 */ int IsActive; // whether the trail is being made
    /* 0x0004 */ int NumAdded;
    /* 0x0010 */ t4Vector LastPosition; // where the last particle was added
    /* 0x0020 */ t4Vector FrontPosition;
    /* 0x0030 */ float Jitter; // wanders between -0.3 and 0.3
    /* 0x0034 */ float Width; // the trail's width
    /* 0x0038 */ float Alpha; // and its strength
    /* 0x0040 */ t4Vector Direction; // the way the spray goes
    /* 0x0050 */ int NumPoints;
    /* 0x0054 */ int NewestPoint;
    /* 0x0060 */ tCarvePoint Points[75];
};

// One throw of particles. Size 0x150.
struct tBoardEmitter {
    tBoardEmitter() {}

    /* 0x000 */ tParticleEmitter Emitter; // drawn while it has particles
    /* 0x140 */ int Texture;              // the texture
    /* 0x144 */ eGMBlendMode Blend;     // how it is blended
};

class cBoardEmitters {
public:
    cBoardEmitters();
    void reset(); // empties the ring
    void update(cBoarder* boarder);
    void render();

    /* 0x0000 */ int NumEmitters;
    /* 0x0004 */ int OldestEmitter;
    /* 0x0008 */ int IsInAir;
    /* 0x000C */ float AirRate; // the particles a second thrown in the air
    /* 0x0010 */ t4Vector LastSparkPosition; // where the last sparks were thrown from
    /* 0x0020 */ int IsSparking;      // set while sparks are being thrown
    /* 0x0024 */ tBoarderRenderVector GlowLight; // the colour, alpha first
    /* 0x0040 */ tBoardEmitter Emitters[40];
};

// The rider's surface type; retail's stores of it don't alias the ints beside it, so it is an enum.
enum tTrailSurface { kTrailSurface0, kTrailSurface19 = 19 }; // descriptive name

// A record of the trail: the two edges of the board. Size 0x40.
struct tBoardTrailRecord {
    tBoardTrailRecord() {}

    /* 0x00 */ t4Vector Right;
    /* 0x10 */ t4Vector Left;
    /* 0x20 */ float RightLight; // the right edge's share of the light
    /* 0x24 */ float LeftLight; // the left edge's
    /* 0x28 */ float Fade; // fades the record in and out
    /* 0x2C */ float RightAlpha;
    /* 0x30 */ float LeftAlpha;
    /* 0x34 */ tTrailSurface SurfaceType; // what he rode on
    /* 0x38 */ bool IsEnd; // the strip stops here
    /* 0x3C */ float Width; // of the texture
};

// The trail: a ring of up to 100 records.
class cBoardTrailRing {
public:
    // Descriptive name: fades the oldest records.
    void fadeEnd(int count)
    {
        if (count > 0) {
            int index = NextRecord - NumRecords + count;
            for (int i = 0; i < count; i++, index--) {
                if (index < 0) {
                    index += 100;
                }
                ASSERT(static_cast<unsigned int>(index) < 100);
                Records[index].Fade -= 0.1f;
                if (Records[index].Fade < 0.0f) {
                    Records[index].Fade = 0.0f;
                }
                Records[index].RightAlpha = Records[index].RightLight * Records[index].Fade;
                Records[index].LeftAlpha = Records[index].LeftLight * Records[index].Fade;
            }
        }
    }
    cBoardTrailRing();
    void reset();
    float getLight(cBoarderHandler* handler, const t4Vector& direction);
    void update(cBoarder* boarder);
    void render();
    void renderSide(int side);

    /* 0x0000 */ tBoardTrailRecord Current;
    /* 0x0040 */ tBoardTrailRecord Records[100];
    /* 0x1940 */ int NextRecord; // the next record to write
    /* 0x1944 */ int NumRecords; // the number of records in use
    /* 0x1948 */ float TrailFade; // goes up to 1 while the trail is made
    /* 0x194C */ float LightSide; // the side the light is on, from -1 (right) to 1 (left)
    /* 0x1950 */ bool HasCurrent; // whether the current record is drawn
    /* 0x1960 */ t4Vector LastPosition; // where the last record was made
    /* 0x1970 */ t4Vector LastDirection; // the direction of travel then
    /* 0x1980 */ float LastWidth; // the trail's width then
};

// A strip of up to 25 points of snow that the board throws up. Size 0x3C0.
struct tSnowStrip {
    tSnowStrip() {}

    /* 0x000 */ t4Vector Offsets[25]; // where the points started, from Position
    /* 0x190 */ t4Vector Velocities[25]; // their velocities
    /* 0x320 */ t4Vector Position;
    /* 0x330 */ t4Vector Velocity; // the velocity of the whole strip
    /* 0x340 */ float Alphas[25]; // the alpha of each point
    /* 0x3A4 */ tBoarderRenderVector Colour; // the colour, alpha first
    /* 0x3B4 */ int NumPoints; // the points in use
    /* 0x3B8 */ float Age; // the strip's age
    /* 0x3BC */ float Life; // the age it ends at
};

// The strips, a part of cSnowBursts. Size 0x12E0.
class cSnowStrips {
public:
    cSnowStrips();
    void reset(); // empties it
    void addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& a, const t4Vector& b);
    void render();
    void addLanding(cBoarder* boarder, float amount);
    // Two shapes of a strip: a ring and a fan.
    void shapeArch(tSnowStrip& strip, float size, const t4Vector& lean, const t4Vector& side, const t4Vector& up,
                       float jitter, float alpha, float along);
    void shapeFan(tSnowStrip& strip, float size, const t4Vector& lean, const t4Vector& side, const t4Vector& up,
                       const t4Vector& across, float width, float alpha, float along);
    // Where a point of a strip is, a time after the strip's age.
    t4Vector getPoint(const tSnowStrip* strip, int index, float time);
    void update(cBoarder* boarder);

    /* 0x0000 */ t4Vector LastPosition; // where the last strip was laid
    /* 0x0010 */ float RecentTrail;
    /* 0x0014 */ float NextStripTime; // the time to the next strip
    /* 0x0018 */ int NumStrips;   // the strips in use
    /* 0x001C */ int NewestStrip;   // the newest one
    /* 0x0020 */ tSnowStrip Strips[5];
};

// One cloud of thrown snow. Size 0x50.
struct tSnowBurst {
    /* 0x00 */ t4Vector Position; // where it started
    /* 0x10 */ t4Vector Direction; // the snow's normal: it rises along it as it grows
    /* 0x20 */ tBoarderRenderVector Colour; // the colour, alpha first
    /* 0x30 */ t2Vector TexCorners[2]; // the texture corners
    /* 0x40 */ float Age;       // its age
    /* 0x44 */ int Texture;         // the texture, from 24 on
    /* 0x48 */ float MaxAlpha;       // the most opaque it gets
};

class cSnowBursts {
public:
    cSnowBursts();
    void reset(); // empties it
    void addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& a, const t4Vector& b);
    void addLanding(cBoarder* boarder, float speed);
    void update(cBoarder* boarder);
    void render();
    void addParticle(const tBoarderRenderVector& colour, const t4Vector& position, const t4Vector& a,
                       const t4Vector& b, float amount);

    /* 0x0000 */ tSnowBurst Bursts[30];
    /* 0x0960 */ int NumBursts;
    /* 0x0964 */ int OldestBurst;
    /* 0x0968 */ float RecentBursts;
    /* 0x096C */ float Strength;
    /* 0x0970 */ cSnowStrips Strips;
};

// A puff of powder around the board. It moves with the board, so it has no position of its own. Size 0x34.
struct tPowderPuff {
    /* 0x00 */ float Age; // its age
    /* 0x04 */ t2Vector TexCorners[2]; // the texture corners
    /* 0x14 */ float Along; // how far along Forward of the ring it starts
    /* 0x18 */ float Across; // and along Side
    /* 0x1C */ int Texture; // the texture, from 24 on
    /* 0x20 */ float MaxAlpha; // the most opaque it gets
    /* 0x24 */ float FadeInTime; // the age it has faded in at
    /* 0x28 */ float Life; // the age it ends at
    /* 0x2C */ float MinSize; // its smallest size
    /* 0x30 */ float EndSize; // its size at the end
};

class cPowderPuffs {
public:
    cPowderPuffs();
    ~cPowderPuffs();
    void reset(); // empties the ring
    void update(cBoarder* boarder);
    void render();

    /* 0x0000 */ t4Vector Centre; // where the particles come from
    /* 0x0010 */ t4Vector Forward;
    /* 0x0020 */ t4Vector Side;
    /* 0x0030 */ t4Vector Up;
    /* 0x0040 */ tBoarderRenderVector Colour; // the colour, alpha first
    /* 0x0050 */ tPowderPuff Puffs[64];
    /* 0x0D50 */ int NumPuffs; // the particles in use
    /* 0x0D54 */ int OldestPuff; // the oldest one
};

// The effects object at 0x3E0 of cBoarderRender (unnamed; its allocation is called "BoardSpray"). Size 0xC360.
class cBoardSpray {
public:
    void update(cBoarder* boarder);
    void render();
    void reset();
    void addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& a, const t4Vector& b);
    void addLanding(cBoarder* boarder, float speed);

    /* 0x0000 */ cSnowPuffs Puffs;
    /* 0x1C20 */ cCarveSpray Carve;
    /* 0x4B60 */ cBoardEmitters Emitters;
    /* 0x8020 */ cBoardTrailRing Trail;
    /* 0x99B0 */ cSnowBursts Bursts;
    /* 0xB600 */ cPowderPuffs Powder;
};
} // namespace ssx::online::ssx1::ride

#endif /* RIDE1_AI_BOARDSPRAY_H */
