// Copied from SSX Tricky's decomp (render/drawlayers.h): changed only to run in SSX Online (// ONLINE:).
#ifndef HUD_DRAWLAYERS_H
#define HUD_DRAWLAYERS_H


namespace ssx::online::tricky::hud {
// The draw layers (cGraphicsMan::SetDrawLayer), from 0 to 19: a higher one is drawn later, so that it lies on top. All the names
// are descriptive, after what is drawn in the layer. Each screen counts for itself, so the same number has several names. A
// panel (drawBackdrop) takes the layer it is given and the next one, a shadowed text its own and the one below.

// The world of a race, and the last layer, which lies on top of everything.
enum tDrawLayer {
    DRAW_LAYER_SKY = 0,
    DRAW_LAYER_SHADOW_TEXTURE = 1, // the riders' shadows, before the terrain that shows them
    DRAW_LAYER_TERRAIN = 2, // and the trails of the boards on it
    DRAW_LAYER_SCENE = 2, // the front end's scene, under its texts and pictures
    DRAW_LAYER_OBJECTS = 3, // where a frame starts
    DRAW_LAYER_FOG = 4,
    DRAW_LAYER_BLACK_SCREEN = 6, // the black before and on the start screen, and before a race is left
    DRAW_LAYER_TOP = 19
};

// The overlays of a race.
enum tOverlayLayer {
    // Where each overlay's two passes start.
    OVERLAY_LAYER_BACK = 4,
    OVERLAY_LAYER_FRONT = 9,

    FINISH_LAYER_TIME = 7,
    FINISH_LAYER_MEDAL = 13, // and the place
    FADE_LAYER = 11, // the white of a rider's fade

    // The results and the entry of a name.
    RESULTS_LAYER_PANEL = 5,
    RESULTS_LAYER_DIVIDER = 5,
    RESULTS_LAYER_TEXT = 7,
    RESULTS_LAYER_MEDAL = 7,
    RESULTS_LAYER_LETTER_CURSOR = 7,
    RESULTS_LAYER_LIST_MEDAL = 15,
    RESULTS_LAYER_CHANGE_BAR_BACK = 16, // of the bars that show how a value has changed
    RESULTS_LAYER_CHANGE_BAR = 17,

    // The points that are given out after a race.
    POINTS_LAYER_PANEL = 12,
    POINTS_LAYER_CONTENTS = 15,

    // The pause menu, the choice of what comes next and the help before a race.
    MENU_LAYER_PANEL = 14,
    MENU_LAYER_CONTENTS = 16,
    MENU_LAYER_BAR_EMPTY = 16,
    MENU_LAYER_BAR_FILLED = 17,
    MENU_LAYER_HELP_TEXT = 17,

    // The question or message on top of another panel.
    MESSAGE_LAYER_PANEL = 16,
    MESSAGE_LAYER_TEXT = 18,
    PROMPT_LAYER_PANEL = 17
};

} // namespace ssx::online::tricky::hud

#endif /* HUD_DRAWLAYERS_H */
