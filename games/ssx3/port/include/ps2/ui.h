// Anchors for the UI's elements (.lui files), so that one layout suits every shape of picture.
//
// The UI is laid out on a 640x480 screen, which stays 4:3 in the middle of a wider picture. An element's anchor says
// how it uses the space beside that screen. Anchors only change where things are drawn, never the positions the game
// keeps, and at 4:3 there is no such space, so nothing moves.
//
// The install step writes them into bits 10-12 of tUIBaseObject::mBaseFlags, which no retail file uses
// (games/ssx3/src/lui.cpp, with the same values). They count for the elements of a group, which every element on a
// screen is in; a group's anchor takes everything inside along.
#ifndef PS2_UI_H
#define PS2_UI_H

enum ePortUIAnchor {
    kPortUIAnchorNone = 0,
    kPortUIAnchorLeft = 1,    // moves out to the picture's left edge
    kPortUIAnchorRight = 2,   // and to the right edge
    kPortUIAnchorStretch = 3, // vector shapes: the left half's corners go left and the right half's right; icons: both sides
    kPortUIAnchorSpread = 4,  // moves as if the screen were as wide as the picture, keeping its size
    kPortUIAnchorEdges = 5,   // vector shapes: corners past a side of the screen go to that side of the picture
    kPortUIAnchorInside = 6,  // stays, and isn't drawn while beside the screen: the game parks it there to hide it
};

// The width beside the 640x480 screen on either side, in its units (0 at 4:3, about 107 at 16:9).
float port_ui_margin();

static inline int portUIAnchorOfFlags(int baseFlags) { return (baseFlags >> 10) & 7; }

// How far an element at x (on the screen) moves when drawn.
static inline float portUIAnchorOffset(int anchor, float x)
{
    switch (anchor) {
    case kPortUIAnchorLeft:
        return -port_ui_margin();
    case kPortUIAnchorRight:
        return port_ui_margin();
    case kPortUIAnchorSpread:
        return (x - 320.0f) * port_ui_margin() / 320.0f;
    default:
        return 0.0f;
    }
}

// How far the anchors of the groups being drawn, and of the element itself, have moved it so far. An icon that turns does
// so round its place on the 4:3 screen, together with the offset it is drawn at, so it has to leave this out of that:
// the menus' snowflakes, which spin as they cross, were swung back from the picture's sides.
extern float port_ui_shift;

// Whether an element from x to x + width is parked beside the screen.
static inline bool portUIAnchorHides(int anchor, float x, float width)
{
    return anchor == kPortUIAnchorInside && (x >= 640.0f || x + width <= 0.0f);
}

// How far a shape's corner at x moves.
static inline float portUICornerOffset(int anchor, float x)
{
    if (anchor == kPortUIAnchorStretch) {
        return x < 320.0f ? -port_ui_margin() : port_ui_margin();
    }
    if (anchor == kPortUIAnchorEdges) {
        return x <= 4.0f ? -port_ui_margin() : x >= 636.0f ? port_ui_margin() : 0.0f;
    }
    return 0.0f;
}

// How far the race HUD's element at x moves (cOVStateHUD1P::tHUDDef, placed by code rather than a file). Each player's
// elements are near a side or in the middle: of the screen, or in split screen of its left half, x 160 (the right half
// is the mirror image).
static inline float portHUDOffset(float x)
{
    if (x < 90.0f) {
        return -port_ui_margin();
    }
    if (x < 230.0f) {
        return -port_ui_margin() * 0.5f;
    }
    return x > 540.0f ? port_ui_margin() : 0.0f;
}

// A picture that a UI texture bank finds by name, at u and v in a texture: where it is one of a controller's buttons, the
// player may want another in its place (port/game/graphics_record.cpp, games/common/port/button_prompts.h). Gone: the
// texture is given back.
void port_ui_picture(int texture, unsigned int hashName, float left, float top, float right, float bottom);
void port_ui_pictures_gone(int texture);

#endif /* PS2_UI_H */
