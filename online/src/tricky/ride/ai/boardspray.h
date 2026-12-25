// Copied from SSX Tricky's decomp (ai/boardspray.h): changed only to run in SSX Online (// ONLINE:).
#ifndef RIDE_AI_BOARDSPRAY_H
#define RIDE_AI_BOARDSPRAY_H

#include "riding.h"
#include "math/vector2.h"
#include "render/graphicsman.h"
#include "render/particleemitter.h"
#include "util/surfprop.h"

namespace ssx::online::tricky::ride {
class cBoarder;
class cBoarderHandler;

// A puff of snow behind the board. Size 0x70.
struct tSnowPuff {
    // It grows to EndSize at the end of its life.
    float getSize()
    {
        float size = EndSize / Life * Age;
        if (size < MinSize) {
            return MinSize;
        }
        return size;
    }

    /* 0x00 */ float Age;
    /* 0x04 */ t2Vector TexCorners[2];
    /* 0x20 */ t4Vector Position; // where it started
    /* 0x30 */ t4Vector Direction; // the way it rises
    /* 0x40 */ int Texture; // 0 to 3, from the loader's texture 24 on
    /* 0x44 */ float MaxAlpha; // the most opaque it gets
    /* 0x48 */ tARGB Colour;
    /* 0x58 */ float FadeInTime; // the age it has faded in at
    /* 0x5C */ float Life; // the age it ends at
    /* 0x60 */ float MinSize;
    /* 0x64 */ float EndSize;
};

class cSnowPuffs {
public:
    cSnowPuffs();
    ~cSnowPuffs();
    // Forgets all puffs.
    void reset();
    // Ages the puffs and adds one where the board has moved far enough.
    void update(cBoarder* boarder);
    // Draws the puffs.
    void render();

    enum { kMaxPuffs = 64 };

    /* 0x0000 */ t4Vector LastPosition; // where the last particle was made
    /* 0x0010 */ tSnowPuff Puffs[kMaxPuffs];
    /* 0x1C10 */ int NumPuffs;
    /* 0x1C14 */ int OldestPuff;
};

// One place along the wave of snow a carving board throws up. Size 0xA0.
struct tCarvePoint {
    /* 0x00 */ t4Vector Positions[4]; // the points across the trail
    /* 0x40 */ t4Vector Velocities[4];
    /* 0x80 */ tARGB Colour;
    /* 0x90 */ float TexU; // where its texture is along the trail
    /* 0x94 */ float Age;
    /* 0x98 */ char Unknown98[4]; // nothing uses it
    /* 0x9C */ bool IsEnd; // the trail stops here
};

class cCarveSpray {
public:
    cCarveSpray();
    // Forgets the trail.
    void reset();
    // Moves the trail's points and adds to it while the rider carves through the snow.
    void update(cBoarder* boarder);
    // Draws the trail.
    void render();
    // Adds a point of about this colour at the start of the trail, which breaks off there if isEnd is set.
    void addParticle(const tARGB& colour, bool isEnd);
    // Sets the place, the speed and the opacity of the trail's newest point.
    void placeNewest(const t4Vector& position, const t4Vector& across, const t4Vector& direction,
                       const t4Vector& velocity, float width, float alpha);

    enum { kMaxPoints = 75 };

    /* 0x0000 */ bool IsActive;
    /* 0x0004 */ int NumAdded; // since the wave began; it moves the texture along
    /* 0x0010 */ t4Vector LastPosition; // where the last particle was added
    /* 0x0020 */ t4Vector FrontPosition; // the board's front end, where the wave starts
    /* 0x0030 */ float Jitter; // wanders between -0.3 and 0.3
    /* 0x0034 */ float Width;
    /* 0x0038 */ float Alpha;
    /* 0x0040 */ t4Vector Direction; // the way the spray goes
    /* 0x0050 */ int NumPoints;
    /* 0x0054 */ int NewestPoint; // the next older one stands after it
    /* 0x0060 */ tCarvePoint Points[kMaxPoints];
    t4Vector NewestMoved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f); // ONLINE: with the board, in the last step
};

// One throw of particles. Size 0x150.
struct tBoardEmitter {
    tBoardEmitter() {}

    /* 0x000 */ tParticleEmitter Emitter; // drawn while it has particles
    /* 0x140 */ int Texture;
    /* 0x144 */ eGMBlendMode Blend;
};

class cBoardEmitters {
public:
    cBoardEmitters();
    // Forgets all emitters.
    void reset();
    // Steps the emitters and starts a new one behind the board, by the ground.
    void update(cBoarder* boarder);
    // Draws the emitters.
    void render();

    enum { kMaxEmitters = 40 };

    /* 0x0000 */ int NumEmitters;
    /* 0x0004 */ int OldestEmitter;
    /* 0x0008 */ bool IsInAir;
    /* 0x000C */ float AirRate; // the particles a second thrown in the air
    /* 0x0010 */ t4Vector LastSparkPosition; // where the last sparks were thrown from
    /* 0x0020 */ bool IsSparking;
    /* 0x0024 */ tARGB GlowLight; // added to the light on the rider, from sparks or glowing hands
    /* 0x0040 */ tBoardEmitter Emitters[kMaxEmitters];
};

// A record of the board's trail: its two edges. Size 0x40.
struct tBoardTrailRecord {
    tBoardTrailRecord() {}

    /* 0x00 */ t4Vector Right;
    /* 0x10 */ t4Vector Left;
    /* 0x20 */ float RightLight; // the right edge's share of the light
    /* 0x24 */ float LeftLight; // the left edge's
    /* 0x28 */ float Fade; // fades the record in and out
    /* 0x2C */ float RightAlpha;
    /* 0x30 */ float LeftAlpha;
    /* 0x34 */ eSurfaceType SurfaceType; // of the snow under the rider
    /* 0x38 */ bool IsEnd; // the strip stops here
    /* 0x3C */ float Width; // of the texture
};

// The trail the board leaves in the snow.
class cBoardTrailRing {
public:
    // Fades the oldest records.
    void fadeEnd(int count)
    {
        if (count > 0) {
            int index = NextRecord - NumRecords + count;
            for (int i = 0; i < count; i++, index--) {
                if (index < 0) {
                    index += kMaxRecords;
                }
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
    // Forgets the trail of the board.
    void reset();
    // How much light the rider gets from a direction.
    float getLight(cBoarderHandler* handler, const t4Vector& direction);
    // Makes the trail of the board, a new record when the rider has moved or turned far enough.
    void update(cBoarder* boarder);
    // Draws both sides of the trail.
    void render();
    // Draws one side of the trail as strips.
    void renderSide(int side);

    enum { kMaxRecords = 100 };

    /* 0x0000 */ tBoardTrailRecord Current;
    /* 0x0040 */ tBoardTrailRecord Records[kMaxRecords];
    /* 0x1940 */ int NextRecord;
    /* 0x1944 */ int NumRecords;
    /* 0x1948 */ float TrailFade; // goes up to 1 while the trail is made
    /* 0x194C */ float LightSide; // the side the light is on, from -1 (right) to 1 (left)
    /* 0x1950 */ bool HasCurrent; // whether Current is a piece of the trail
    /* 0x1960 */ t4Vector LastPosition; // where the last record was made
    /* 0x1970 */ t4Vector LastDirection; // the direction of travel then
    /* 0x1980 */ float LastWidth; // the trail's width then
    bool IsRecordNew; // ONLINE: made in the last step, so still at the board; and how far that came in it
    t4Vector CurrentMoved;
};

// A strip of thrown snow: points that fly apart from one place. Size 0x3C0.
struct tSnowStrip {
    tSnowStrip() {}

    enum { kMaxPoints = 25 };

    /* 0x000 */ t4Vector Offsets[kMaxPoints]; // where the points started, from Position
    /* 0x190 */ t4Vector Velocities[kMaxPoints]; // their velocities
    /* 0x320 */ t4Vector Position;
    /* 0x330 */ t4Vector Velocity;
    /* 0x340 */ float Alphas[kMaxPoints]; // the alpha of each point
    /* 0x3A4 */ tARGB Colour;
    /* 0x3B4 */ int NumPoints;
    /* 0x3B8 */ float Age;
    /* 0x3BC */ float Life; // the age it ends at
};

// The strips of snow from landings, from braking and from what drags through the snow. Size 0x12E0.
class cSnowStrips {
public:
    cSnowStrips();
    // Forgets all strips.
    void reset();
    // Lays a strip where the rider is, when the rider has moved far enough.
    void addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& velocity,
                  const t4Vector& normal);
    // Draws every strip that is alive and in view.
    void render();
    // Throws up a strip from a landing, by the speed of it.
    void addLanding(cBoarder* boarder, float amount);
    // Shapes a strip as an arch of uneven radius, rising along the normal.
    void shapeArch(tSnowStrip& strip, float size, const t4Vector& normal, const t4Vector& forward, const t4Vector& side,
                   float jitter, float alpha, float rise);
    // Shapes a strip as a fan that tapers to its two ends.
    void shapeFan(tSnowStrip& strip, float size, const t4Vector& normal, const t4Vector& forward, const t4Vector& side,
                  const t4Vector& across, float width, float alpha, float rise);
    // Where a point of a strip is at its age, for a share of its flight.
    // ONLINE: or some time ago.
    t4Vector getPoint(const tSnowStrip* strip, int index, float time, float ago = 0.0f);
    // Throws up a strip when the rider digs an edge in, and moves the old ones.
    void update(cBoarder* boarder);

    enum { kMaxStrips = 5 };

    /* 0x0000 */ t4Vector LastPosition; // where the last strip was laid
    /* 0x0010 */ float RecentTrail; // goes up with each strip addTrail lays, and fades; above 0.3 it lays no more
    /* 0x0014 */ float NextStripTime;
    /* 0x0018 */ int NumStrips;
    /* 0x001C */ int NewestStrip;
    /* 0x0020 */ tSnowStrip Strips[kMaxStrips];
};

// One cloud of thrown snow. Size 0x50.
struct tSnowBurst {
    /* 0x00 */ t4Vector Position; // where it started
    /* 0x10 */ t4Vector Direction; // the way it rises
    /* 0x20 */ tARGB Colour;
    /* 0x30 */ t2Vector TexCorners[2];
    /* 0x40 */ float Age;
    /* 0x44 */ int Texture; // the texture, from 24 on
    /* 0x48 */ float MaxAlpha; // the most opaque it gets
};

class cSnowBursts {
public:
    cSnowBursts();
    // Forgets all bursts and strips.
    void reset();
    // Adds a strip and a burst where the rider is.
    void addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& velocity,
                  const t4Vector& normal);
    // Throws up spray around the board, more of it the harder the landing.
    void addLanding(cBoarder* boarder, float speed);
    // Throws up spray while the rider digs an edge in, and moves the old bursts.
    void update(cBoarder* boarder);
    // Draws the landing marks and the bursts.
    void render();
    // Adds one burst in the light's colour, moving over the surface.
    void addParticle(const tARGB& colour, const t4Vector& position, const t4Vector& normal,
                     const t4Vector& velocity, float amount);

    enum { kMaxBursts = 30 };

    /* 0x0000 */ tSnowBurst Bursts[kMaxBursts];
    /* 0x0960 */ int NumBursts;
    /* 0x0964 */ int OldestBurst;
    /* 0x0968 */ float RecentBursts; // goes up with each burst, and fades; when high, addTrail adds no more
    /* 0x096C */ float Strength; // how much is still thrown up; it goes down to 0
    /* 0x0970 */ cSnowStrips Strips;
};

// A puff of powder around the board. It moves with the board, so it has no position of its own. Size 0x34.
struct tPowderPuff {
    // It grows to EndSize at the end of its life.
    float getSize()
    {
        float size = EndSize / Life * Age;
        if (size < MinSize) {
            return MinSize;
        }
        return size;
    }

    /* 0x00 */ float Age;
    /* 0x04 */ t2Vector TexCorners[2];
    /* 0x14 */ float Along; // where it starts along the way the rider goes
    /* 0x18 */ float Across; // and to the side of it
    /* 0x1C */ int Texture; // 0 to 3, from the loader's texture 24 on
    /* 0x20 */ float MaxAlpha; // the most opaque it gets
    /* 0x24 */ float FadeInTime; // the age it has faded in at
    /* 0x28 */ float Life; // the age it ends at
    /* 0x2C */ float MinSize;
    /* 0x30 */ float EndSize;
};

class cPowderPuffs {
public:
    cPowderPuffs();
    ~cPowderPuffs();
    // Forgets all puffs.
    void reset();
    // Ages the puffs and adds some along the board on powder, more the faster the rider goes.
    void update(cBoarder* boarder);
    // Draws the puffs.
    void render();

    enum { kMaxPuffs = 64 };

    /* 0x0000 */ t4Vector Centre; // where the particles come from
    /* 0x0010 */ t4Vector Forward;
    /* 0x0020 */ t4Vector Side;
    /* 0x0030 */ t4Vector Up;
    /* 0x0040 */ tARGB Colour;
    /* 0x0050 */ tPowderPuff Puffs[kMaxPuffs];
    /* 0x0D50 */ int NumPuffs;
    /* 0x0D54 */ int OldestPuff;
    t4Vector CentreMoved = t4Vector(0.0f, 0.0f, 0.0f, 0.0f); // ONLINE: in the last step
};

// What a board throws up as it rides, all kinds together (the game allocates it as "BoardSpray"). Size 0xC360.
class cBoardSpray {
public:
    // Updates all sprays and trails of the rider.
    void update(cBoarder* boarder);
    // Draws all sprays and trails of the rider.
    void render();
    // Forgets all sprays and trails of the rider.
    void reset();
    // Hands a trail to the landing spray.
    void addTrail(cBoarder* boarder, const t4Vector& position, const t4Vector& velocity,
                  const t4Vector& normal);
    // Hands a landing to the spray.
    void addLanding(cBoarder* boarder, float speed);

    /* 0x0000 */ cSnowPuffs Puffs;
    /* 0x1C20 */ cCarveSpray Carve;
    /* 0x4B60 */ cBoardEmitters Emitters;
    /* 0x8020 */ cBoardTrailRing Trail;
    /* 0x99B0 */ cSnowBursts Bursts;
    /* 0xB600 */ cPowderPuffs Powder;
};

} // namespace ssx::online::tricky::ride

#endif /* RIDE_AI_BOARDSPRAY_H */
