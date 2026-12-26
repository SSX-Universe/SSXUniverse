// The photo mode's side towards the port (ps2/photo.h has the game's).
#ifndef PORT_GAME_PHOTO_MODE_H
#define PORT_GAME_PHOTO_MODE_H

#include <stdint.h>

namespace port {

struct PadState;

namespace photo {

extern const char kMenuRow[]; // its button on the launcher's in-game menu

bool available(); // whether that button can be used now; any thread
void open();      // the button was chosen; any thread

// Before every update: until cGame::update says otherwise there is nothing to take a picture of.
void begin_update();
// What the game sees of a controller: nothing while the photo mode has it, nor what was held as it ended.
void filter_pad(int port, PadState* state);

} // namespace photo
} // namespace port

#endif
