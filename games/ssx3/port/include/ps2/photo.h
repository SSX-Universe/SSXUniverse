// The photo mode (port/game/photo_mode.cpp): the game stands still while the player flies a camera round it.
#ifndef PS2_PHOTO_H
#define PS2_PHOTO_H

class cGame;

// cGame::update, once the course is there to be seen: whether the photo mode is on, and so nothing else may move.
bool port_photo_mode_update(cGame* game);
// cGame::render, before the HUD: whether it is on, which leaves the HUD out. Draws its own hints.
bool port_photo_mode_render(cGame* game);

#endif
