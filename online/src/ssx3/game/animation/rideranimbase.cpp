// Copied from SSX 3 (the decomp's src/animation/rideranimbase.cpp).
#include "common.h"
#include "outside.h"
#include "bx/bxutil.h"
#include "ai/rideranim.h"
#include "eamath.h" // tquat::setAxisAngle, an inline
#include "animation/animmodel.h"
#include "animation/animsequencer.h"
#include "animation/animdatabase.h"
#include "animation/gameanimmap.h"

namespace ssx::online::ssx3::game {

// How each AI animation plays, indexed by tAIAnimID.
tAIAnimPlayAttr cAIAnimEventMap::AnimPlayAttr[] = {
    { kANCAT_Cruise, 8, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 0, 4, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 0, 7, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 4, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 4, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 3, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 4, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 3, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 3, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 6, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 2, 0, kSEQR_Body, 0.4f, 0.0f, 0.0f },
    { kANCAT_Cruise, 2, 0, kSEQR_Body, 0.4f, 0.0f, 0.0f },
    { kANCAT_Cruise, 4, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 4, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Bobble, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Bobble, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Railslide, 5, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Railslide, 5, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Railslide, 5, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 0, 3, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Cruise, 0, 3, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 0, 9, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 14, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 14, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Land, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 15, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 13, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 13, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 0, 9, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 14, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 14, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Land, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 15, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 13, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_BoardPress, 13, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 9, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 9, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Handplant, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_RailSpin, 0, 6, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_RailSpin, 0, 6, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_RailSpin, 0, 6, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_RailSpin, 0, 6, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_RailSpin, 0, 6, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_RailSpin, 0, 6, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Bump, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Bump, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Bump, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Bump, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Bump, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Bump, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 4, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 6, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 6, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Land, 0, 6, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Grab, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Tweak, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 0, 5, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_Uber, 2, 0, kSEQR_Graft, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 10, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 0, 8, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 10, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 0, 8, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 10, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 0, 8, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 10, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_UberGrind, 0, 8, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Prewind, 7, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 1, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 1, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 1, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_IntoAir, 0, 2, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 12, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirCycle, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_AirAdj, 11, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 1, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_OutOfAir, 0, 1, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_Reaction, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Reaction, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Reaction, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Reaction, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Reaction, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Taunt, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Taunt, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Taunt, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Block, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Punch, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Punch, 0, 0, kSEQR_Graft, 0.23f, 0.23f, 0.33f },
    { kANCAT_Block, 2, 0, kSEQR_GraftCycle, 0.23f, 0.0f, 0.0f },
    { kANCAT_Punch, 2, 0, kSEQR_GraftCycle, 0.23f, 0.0f, 0.0f },
    { kANCAT_Punch, 2, 0, kSEQR_GraftCycle, 0.23f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHit, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHitLoseBoard, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WHitNoBoard, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlideNoBoard, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WTumble, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlideNoBoard, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_WSlide, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WSlide, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WSlide, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WSlide, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WSlideNoBoard, 1, 0, kSEQR_Body, 0.1f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WRecover, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WStuckNoBoard, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_WStuck, 1, 0, kSEQR_Body, 0.0f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_HeadRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_TorsoRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_Num, 2, 0, kSEQR_LegsRel2nd, 0.23f, 0.0f, 0.0f },
    { kANCAT_None, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_None, 2, 0, kSEQR_Graft, 0.23f, 0.23f, 0.0f },
    { kANCAT_None, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_None, 0, 10, kSEQR_Body, 0.23f, 0.0f, 0.0f },
    { kANCAT_None, 2, 0, kSEQR_Body, 0.23f, 0.0f, 0.0f },
};

// The weighted game animations of each AI animation; cAIAnimEventMap::AIDProbVarIndex has each one's run.
tAnimProbVariant cAIAnimEventMap::AnimProbVar[] = {
    { kGAD_G_GATEROCK, 100, 0xFFFFFFFF },
    { kGAD_G_SIT_CYC, 100, 0xFFFFFFFF },
    { kGAD_G_SIT_INTO_CRUISE, 100, 0xFFFFFFFF },
    { kGAD_FL_STAND_CYC, 100, 0xFFFFFFFF },
    { kGAD_FL_CRUISE_INTO_STAND, 100, 0xFFFFFFFF },
    { kGAD_RNORM_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RCROUCH_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RCROUCHSLOW_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RFAST_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RAIR_NORM_CYC, 100, 0xFFFFFFFF },
    { kGAD_RAIR_CROUCH_CYC, 100, 0xFFFFFFFF },
    { kGAD_R_BRAKE_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_R_BRAKE_TS_STOP_CYC, 100, 0xFFFFFFFF },
    { kGAD_R_BRAKE_HS_STOP_CYC, 100, 0xFFFFFFFF },
    { kGAD_RICE_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RICECROUCH_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_R_BUCKLEOFF, 100, 0xFFFFFFFF },
    { kGAD_RNORM_BOB_HS_1_CYC, 100, 0xFFFFFFFF },
    { kGAD_RNORM_BOB_TS_1_CYC, 100, 0xFFFFFFFF },
    { kGAD_RS_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSFS_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSBS_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_R_SWITCH, 100, 0xFFFFFFFF },
    { kGAD_R_GET_GOING, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_SWITCH, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_INTO, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_OUTOF, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_LAND, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_OLLIE, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_CYC, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_PIVOT_L, 100, 0xFFFFFFFF },
    { kGAD_BP_NOSE_PIVOT_R, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_SWITCH, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_INTO, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_OUTOF, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_LAND, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_OLLIE, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_CYC, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_PIVOT_L, 100, 0xFFFFFFFF },
    { kGAD_BP_TAIL_PIVOT_R, 100, 0xFFFFFFFF },
    { kGAD_HPTS_INTO, 100, 0xFFFFFFFF },
    { kGAD_HPTS_BAL_REFLECT, 100, 0xFFFFFFFF },
    { kGAD_HPTS_TRANS_REFLECT, 100, 0xFFFFFFFF },
    { kGAD_HPTS_EXITBAL_THROUGH, 100, 0xFFFFFFFF },
    { kGAD_HPTS_EXITBAL_REFLECT, 100, 0xFFFFFFFF },
    { kGAD_HPHS_INTO, 100, 0xFFFFFFFF },
    { kGAD_HPHS_BAL_REFLECT, 100, 0xFFFFFFFF },
    { kGAD_HPHS_TRANS_REFLECT, 100, 0xFFFFFFFF },
    { kGAD_HPHS_EXITBAL_THROUGH, 100, 0xFFFFFFFF },
    { kGAD_HPHS_EXITBAL_REFLECT, 100, 0xFFFFFFFF },
    { kGAD_RSREG_INTO_FS, 100, 0xFFFFFFFF },
    { kGAD_RSREG_INTO_BS, 100, 0xFFFFFFFF },
    { kGAD_RSFS_INTO_REG, 100, 0xFFFFFFFF },
    { kGAD_RSFAKIE_INTO_FS, 100, 0xFFFFFFFF },
    { kGAD_RSFAKIE_INTO_BS, 100, 0xFFFFFFFF },
    { kGAD_RSBS_INTO_REG, 100, 0xFFFFFFFF },
    { kGAD_B_FROM_BEHIND, 100, 0xFFFFFFFF },
    { kGAD_B_FROM_FRONT, 100, 0xFFFFFFFF },
    { kGAD_B_FROM_TS, 100, 0xFFFFFFFF },
    { kGAD_B_HARD_FROM_TS, 100, 0xFFFFFFFF },
    { kGAD_B_FROM_HS, 100, 0xFFFFFFFF },
    { kGAD_B_HARD_FROM_HS, 100, 0xFFFFFFFF },
    { kGAD_L_NORMAL, 100, 0xFFFFFFFF },
    { kGAD_L_NORMAL, 100, 0xFFFFFFFF },
    { kGAD_L_MEDIUM, 100, 0xFFFFFFFF },
    { kGAD_L_MEDIUM_2, 100, 0xFFFFFFFF },
    { kGAD_L_HARD, 100, 0xFFFFFFFF },
    { kGAD_L_SWITCH, 100, 0xFFFFFFFF },
    { kGAD_L_SWITCH_HARD, 100, 0xFFFFFFFF },
    { kGAD_L_SPIN_180_CCW, 100, 0xFFFFFFFF },
    { kGAD_L_SPIN_180_CW, 100, 0xFFFFFFFF },
    { kGAD_L_RS_NORMAL, 100, 0xFFFFFFFF },
    { kGAD_L_RSBS_NORMAL, 100, 0xFFFFFFFF },
    { kGAD_L_RSFS_NORMAL, 100, 0xFFFFFFFF },
    { kGAD_G_CHICKEN_SALAD, 100, 0xFFFFFFFF },
    { kGAD_G_INDY, 100, 0xFFFFFFFF },
    { kGAD_G_LEIN, 100, 0xFFFFFFFF },
    { kGAD_G_MELANCHOLY, 100, 0xFFFFFFFF },
    { kGAD_G_METHOD, 100, 0xFFFFFFFF },
    { kGAD_G_MUTE, 100, 0xFFFFFFFF },
    { kGAD_G_NOSE_GRAB, 100, 0xFFFFFFFF },
    { kGAD_G_SEATBELT, 100, 0xFFFFFFFF },
    { kGAD_G_SHIFTY, 100, 0xFFFFFFFF },
    { kGAD_G_SPAGHETTI, 100, 0xFFFFFFFF },
    { kGAD_G_STALEFISH, 100, 0xFFFFFFFF },
    { kGAD_G_STALEMASKY, 100, 0xFFFFFFFF },
    { kGAD_G_STIFFY, 100, 0xFFFFFFFF },
    { kGAD_G_SWISS_CHEESE, 100, 0xFFFFFFFF },
    { kGAD_G_TAIL_GRAB, 100, 0xFFFFFFFF },
    { kGAD_G_INDY_CYC, 100, 0xFFFFFFFF },
    { kGAD_G_METHOD_CYC, 100, 0xFFFFFFFF },
    { kGAD_G_MUTE_CYC, 100, 0xFFFFFFFF },
    { kGAD_G_STALEFISH_CYC, 100, 0xFFFFFFFF },
    { kGAD_G_NOSE_GRAB_CYC, 100, 0xFFFFFFFF },
    { kGAD_G_TAIL_GRAB_CYC, 100, 0xFFFFFFFF },
    { kGAD_TW_CHICKEN_SALAD, 100, 0xFFFFFFFF },
    { kGAD_TW_INDY, 100, 0xFFFFFFFF },
    { kGAD_TW_LEIN, 100, 0xFFFFFFFF },
    { kGAD_TW_MELANCHOLY, 100, 0xFFFFFFFF },
    { kGAD_TW_METHOD, 100, 0xFFFFFFFF },
    { kGAD_TW_MUTE, 100, 0xFFFFFFFF },
    { kGAD_TW_NOSE_GRAB, 100, 0xFFFFFFFF },
    { kGAD_TW_SEATBELT, 100, 0xFFFFFFFF },
    { kGAD_TW_SHIFTY, 100, 0xFFFFFFFF },
    { kGAD_TW_SPAGHETTI, 100, 0xFFFFFFFF },
    { kGAD_TW_STALEFISH, 100, 0xFFFFFFFF },
    { kGAD_TW_STALEMASKY, 100, 0xFFFFFFFF },
    { kGAD_TW_STIFFY, 100, 0xFFFFFFFF },
    { kGAD_TW_SWISS_CHEESE, 100, 0xFFFFFFFF },
    { kGAD_TW_TAIL_GRAB, 100, 0xFFFFFFFF },
    { kGAD_TW_INDY_CYC, 100, 0xFFFFFFFF },
    { kGAD_TW_METHOD_CYC, 100, 0xFFFFFFFF },
    { kGAD_TW_MUTE_CYC, 100, 0xFFFFFFFF },
    { kGAD_TW_STALEFISH_CYC, 100, 0xFFFFFFFF },
    { kGAD_TW_NOSE_GRAB_CYC, 100, 0xFFFFFFFF },
    { kGAD_TW_TAIL_GRAB_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_1_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_1_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_1_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_2_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_2_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_2_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_1_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_1_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_1_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_2_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_2_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_2_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_1_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_1_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_1_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_2_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_2_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_2_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_1_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_1_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_1_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_2_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_2_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_2_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_1_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_1_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_1_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_2_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_2_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_2_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_1_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_1_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_1_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_2_L1, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_2_L2, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_2_L3, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_MAC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_GROMMET, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_ELISE, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_KAORI, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_PSYMON, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_DEITER, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_MOBY, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_AERIEL, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_ROCO, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_ZOE, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_SKELETON, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_STRETCH, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_BEAVER, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_SNOWMAN, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_1_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_1_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_1_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_2_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_2_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_INDY_2_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_1_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_1_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_1_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_2_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_2_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_METHOD_2_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_1_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_1_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_1_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_2_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_2_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_MUTE_2_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_1_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_1_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_1_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_2_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_2_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_STALEFISH_2_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_1_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_1_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_1_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_2_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_2_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSEGRAB_2_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_1_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_1_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_1_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_2_L1_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_2_L2_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAILGRAB_2_L3_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_MAC_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_GROMMET_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_ELISE_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_KAORI_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_PSYMON_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_DEITER_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_MOBY_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_AERIEL_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_ROCO_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_ZOE_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_SKELETON_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_STRETCH_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_NOSE_BEAVER_CYC, 100, 0xFFFFFFFF },
    { kGAD_UBER_TAIL_SNOWMAN_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSBS_INTO_FS_GRIND1, 100, 0xFFFFFFFF },
    { kGAD_RSREG_INTO_FS_GRIND1, 100, 0xFFFFFFFF },
    { kGAD_RSFAKIE_INTO_FS_GRIND1, 100, 0xFFFFFFFF },
    { kGAD_RSFS_INTO_FS_GRIND1, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND1_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND1_BAL_L, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND1_LAND, 100, 0xFFFFFFFF },
    { kGAD_RSFS_OUTOF_GRIND1, 100, 0xFFFFFFFF },
    { kGAD_RSBS_INTO_FS_GRIND2, 100, 0xFFFFFFFF },
    { kGAD_RSREG_INTO_FS_GRIND2, 100, 0xFFFFFFFF },
    { kGAD_RSFAKIE_INTO_FS_GRIND2, 100, 0xFFFFFFFF },
    { kGAD_RSFS_INTO_FS_GRIND2, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND2_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND2_BAL_L, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND2_LAND, 100, 0xFFFFFFFF },
    { kGAD_RSFS_OUTOF_GRIND2, 100, 0xFFFFFFFF },
    { kGAD_RSBS_INTO_FS_GRIND3, 100, 0xFFFFFFFF },
    { kGAD_RSREG_INTO_FS_GRIND3, 100, 0xFFFFFFFF },
    { kGAD_RSFAKIE_INTO_FS_GRIND3, 100, 0xFFFFFFFF },
    { kGAD_RSFS_INTO_FS_GRIND3, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND3_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND3_BAL_L, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND3_LAND, 100, 0xFFFFFFFF },
    { kGAD_RSFS_OUTOF_GRIND3, 100, 0xFFFFFFFF },
    { kGAD_RSBS_INTO_FS_GRIND4, 100, 0xFFFFFFFF },
    { kGAD_RSREG_INTO_FS_GRIND4, 100, 0xFFFFFFFF },
    { kGAD_RSFAKIE_INTO_FS_GRIND4, 100, 0xFFFFFFFF },
    { kGAD_RSFS_INTO_FS_GRIND4, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND4_CYC, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND4_BAL_L, 100, 0xFFFFFFFF },
    { kGAD_RSFS_GRIND4_LAND, 100, 0xFFFFFFFF },
    { kGAD_RSFS_OUTOF_GRIND4, 100, 0xFFFFFFFF },
    { kGAD_PW_JUMP, 100, 0xFFFFFFFF },
    { kGAD_PW_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_PW_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_PW_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_PW_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_PW_MISTY_BS, 100, 0xFFFFFFFF },
    { kGAD_PW_MISTY_FS, 100, 0xFFFFFFFF },
    { kGAD_PW_RODEO_BS, 100, 0xFFFFFFFF },
    { kGAD_PW_RODEO_FS, 100, 0xFFFFFFFF },
    { kGAD_PW_RS_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_PW_RS_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_PW_RS_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_PW_RS_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_PW_RSBS, 100, 0xFFFFFFFF },
    { kGAD_PW_RSBS_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_PW_RSBS_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_PW_RSBS_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_PW_RSBS_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_PW_RSFS, 100, 0xFFFFFFFF },
    { kGAD_PW_RSFS_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_PW_RSFS_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_PW_RSFS_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_PW_RSFS_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_AIR, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_MISTY_BS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_MISTY_FS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RODEO_BS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RODEO_FS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSBS_AIR, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSBS_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSBS_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSBS_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSBS_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSFS_AIR, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSFS_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSFS_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSFS_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_A_INTO_RSFS_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_A_CYC_1, 100, 0xFFFFFFFF },
    { kGAD_A_SWITCH, 100, 0xFFFFFFFF },
    { kGAD_A_SPIN_BS_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_SPIN_FS_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_FLIP_BWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_FLIP_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_MISTY_BS_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_MISTY_FS_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_RODEO_BS_CYC, 100, 0xFFFFFFFF },
    { kGAD_A_RODEO_FS_CYC, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_L, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_FWDL, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_FWD, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_FWDR, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_R, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_BWDR, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_BWD, 100, 0xFFFFFFFF },
    { kGAD_AADJ_INTO_ROT_BWDL, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_AIR, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_SPIN_BS, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_SPIN_FS, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_FLIP_BWD, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_FLIP_FWD, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_MISTY_BS, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_MISTY_FS, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_RODEO_BS, 100, 0xFFFFFFFF },
    { kGAD_A_OUTOF_RODEO_FS, 100, 0xFFFFFFFF },
    { kGAD_REACT_NEG, 100, 0xFFFFFFFF },
    { kGAD_REACT_NEG_2, 100, 0xFFFFFFFF },
    { kGAD_REACT_NEG_3, 100, 0xFFFFFFFF },
    { kGAD_REACT_NEG_4, 100, 0xFFFFFFFF },
    { kGAD_REACT_NEG_5, 100, 0xFFFFFFFF },
    { kGAD_REACT_POS, 100, 0xFFFFFFFF },
    { kGAD_REACT_POS_2, 100, 0xFFFFFFFF },
    { kGAD_REACT_POS_3, 100, 0xFFFFFFFF },
    { kGAD_REACT_POS_4, 100, 0xFFFFFDFB },
    { kGAD_REACT_POS_5, 100, 0xFFFFFFFF },
    { kGAD_HEADCHECK_TS, 100, 0xFFFFFFFF },
    { kGAD_HEADCHECK_HS, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_BWD, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_BWD_2, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_BWD_3, 100, 0xFFFFFFFB },
    { kGAD_TAUNT_BWD_4, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_TS, 100, 0xFFFFFDFB },
    { kGAD_TAUNT_TS_2, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_TS_3, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_TS_4, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_HS, 100, 0xFFFFFFFB },
    { kGAD_TAUNT_HS_2, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_HS_3, 100, 0xFFFFFFFF },
    { kGAD_TAUNT_HS_4, 100, 0xFFFFFFFF },
    { kGAD_BLOCK, 100, 0xFFFFFFFF },
    { kGAD_PUNCH_TS, 100, 0xFFFFFFFF },
    { kGAD_PUNCH_HS, 100, 0xFFFFFFFF },
    { kGAD_BLOCK_CYC, 100, 0xFFFFFFFF },
    { kGAD_PUNCH_TS_CYC, 100, 0xFFFFFFFF },
    { kGAD_PUNCH_HS_CYC, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_LEFT_TO_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_RIGHT_TO_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_BACK_TO_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_BACK_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_FRONT_LOW_TO_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_FRONT_TO_CARTWHEEL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_FRONT_TO_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_FRONT_TO_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_FRONT_TO_ROLL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WH_GRND_FROM_FRONT_TO_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_LEFT_TO_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_RIGHT_TO_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_BACK_TO_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_BACK_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_FRONT_LOW_TO_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_FRONT_TO_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_FRONT_TO_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_FRONT_TO_ROLL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_FRONT_TO_CARTWHEEL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WH_AIR_FROM_FRONT_TO_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_TILT_FWD_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_TILT_BWD_TO_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_HEAD_TO_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_FEET_TO_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_FEET_TO_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_FEET_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_FACE_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_BACK_TO_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_LEFT_TO_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WH_LAND_ON_RIGHT_TO_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WH_BP_NOSE_FWD_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_BP_TAIL_BWD_TO_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WH_LB_FROM_FRONT_LOW_TO_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WH_NB_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WG_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WG_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WG_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WG_ROLL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WG_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WG_CARTWHEEL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WG_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WG_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WG_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WG_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WG_NB_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WGI_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WGI_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WGI_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WGI_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WGI_NB_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WA_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WA_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WA_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WA_ROLL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WA_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WA_CARTWHEEL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WA_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WA_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WA_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WA_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WA_NB_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_ROLL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_CARTWHEEL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WGR_FROM_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_ROLL_RIGHT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_ROLL_LEFT_SIDE, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_ROLL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_ROLL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_CARTWHEEL_FWD, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_CARTWHEEL_BWD, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_BWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_FWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WAR_FROM_BWD_FACE_UP, 100, 0xFFFFFFFF },
    { kGAD_WS_NB_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_WS_FWD_FACE_DOWN, 100, 0xFFFFFFFF },
    { kGAD_SH_STOP_CYC, 100, 0xFFFFFFFF },
    { kGAD_SH_UP_CYC, 100, 0xFFFFFFFF },
    { kGAD_SH_DOWN_CYC, 100, 0xFFFFFFFF },
    { kGAD_SH_LEFT_CYC, 100, 0xFFFFFFFF },
    { kGAD_SH_RIGHT_CYC, 100, 0xFFFFFFFF },
    { kGAD_SH_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_SH_BWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_STOP_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_UP_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_DOWN_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_LEFT_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_RIGHT_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_ST_BWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_STOP_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_UP_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_DOWN_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_LEFT_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_RIGHT_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_FWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_SL_BWD_CYC, 100, 0xFFFFFFFF },
    { kGAD_FE_GEAR_ELISE_CYC, 100, 0x200 },
    { kGAD_FE_GEAR_MOBY_CYC, 100, 0x1 },
    { kGAD_FE_GEAR_MAC_CYC, 100, 0x2 },
    { kGAD_FE_GEAR_GROMMET_CYC, 100, 0x100 },
    { kGAD_FE_GEAR_ZOE_CYC, 100, 0x8 },
    { kGAD_FE_GEAR_KAORI_CYC, 100, 0x4 },
    { kGAD_FE_GEAR_ARIELLE_CYC, 100, 0x20 },
    { kGAD_FE_GEAR_PSYMON_CYC, 100, 0x10 },
    { kGAD_FE_GEAR_DEITER_CYC, 100, 0x40 },
    { kGAD_FE_GEAR_ROCCO_CYC, 100, 0x80 },
    { kGAD_FE_A_CYC, 100, 0xFFFFFFFF },
    { kGAD_FE_CHARSEL_ELISE, 100, 0x200 },
    { kGAD_FE_CHARSEL_MOBY, 100, 0x1 },
    { kGAD_FE_CHARSEL_MAC, 100, 0x2 },
    { kGAD_FE_CHARSEL_GRIFF, 100, 0x100 },
    { kGAD_FE_CHARSEL_ZOE, 100, 0x8 },
    { kGAD_FE_CHARSEL_KAORI, 100, 0x4 },
    { kGAD_FE_CHARSEL_ALLEGRA, 100, 0x20 },
    { kGAD_FE_CHARSEL_PSYMON, 100, 0x10 },
    { kGAD_FE_CHARSEL_VIGGO, 100, 0x40 },
    { kGAD_FE_CHARSEL_NATE, 100, 0x80 },
};

// The sequencers' names (four are this unit's .rodata, two are small data strings).
tAIAnimPlayAttr* cAIAnimEventMap::getAnimPlayAttr(tAIAnimID anim)
{
    return &AnimPlayAttr[anim];
}

// ONLINE: set from outside, out of the player's own copy of the game.
const tAnimVariantList* cAIAnimEventMap::Variants = 0;

// Records where each AI animation's variants start and how many there are. The list keeps one animation's
// variants together.
void cAIAnimEventMap::initMaps()
{
    tAnimVariantList variants = *Variants;
    for (int i = 0; i < kAID_Num; i++) {
        AIDProbVarIndex[i].NumVar = 0;
    }
    int anim = kAID_Invalid;
    for (int i = 0; i < 472; i++) {
        if (variants.AIDs[i] != anim) {
            anim = variants.AIDs[i];
            AIDProbVarIndex[anim].StartIndex = i;
        }
        AIDProbVarIndex[anim].NumVar++;
    }
}

// Picks one of the AI animation's variants that passes the filter, weighted by probability.
tGameAnimDataID cAIAnimEventMap::mapAIDToGAD(tAIAnimID anim, unsigned int filter) const
{
    int start = AIDProbVarIndex[anim].StartIndex;
    int num = AIDProbVarIndex[anim].NumVar;
    if (num == 1) {
        return AnimProbVar[start].GameAnim;
    }
    if (num <= 0) { // ONLINE: the player's copy of the game doesn't say
        return static_cast<tGameAnimDataID>(0);
    }
    int end = start + num;
    int total = 0;
    for (int i = start; i < end; i++) {
        if ((AnimProbVar[i].Filter & filter) == filter) {
            total += AnimProbVar[i].Prob;
        }
    }
    if (total <= 0) { // ONLINE
        return AnimProbVar[start].GameAnim;
    }
    int pick = _AIrand() % total;
    for (int i = start; i < end; i++) {
        if ((AnimProbVar[i].Filter & filter) == filter) {
            pick -= AnimProbVar[i].Prob;
            if (pick <= 0) {
                return AnimProbVar[i].GameAnim;
            }
        }
    }
    return AnimProbVar[end - 1].GameAnim;
}

const char* cAIAnimEventMap::getAnimName(tAIAnimID anim)
{
    return "--error--";
}

void cRiderAnimBase::initAIAnimEventMap()
{
    AIAnimEventMap = new cAIAnimEventMap;
    AIAnimEventMap->initMaps();
}

void cRiderAnimBase::purgeAIAnimEventMap()
{
    delete AIAnimEventMap;
    AIAnimEventMap = 0;
}

cRiderAnimBase::cRiderAnimBase()
{
    AnimModel = 0;
    Sequencer = new cAnimSequencer[kSEQR_Num];
    for (int i = 0; i < kSEQR_Num; i++) {
        Sequencer[i].init();
    }
    reset();
}

cRiderAnimBase::~cRiderAnimBase()
{
    for (int i = 0; i < kSEQR_Num; i++) {
        Sequencer[i].expireAll();
    }
    delete[] Sequencer;
}

cAnimSequencer* cRiderAnimBase::getSequencer(tAIAnimSequencerID sequencer)
{
    return &Sequencer[sequencer];
}

const char* cRiderAnimBase::getAIAnimName(tAIAnimID anim) const
{
    return cAIAnimEventMap::getAnimName(anim);
}

void cRiderAnimBase::reset()
{
    for (int i = 0; i < kSEQR_Num; i++) {
        Sequencer[i].expireAll();
        CurrentAnimID[i] = kAID_Invalid;
    }
    IsFlipped = false;
    FrameRateFactor = 1.0f;
    OrientationOffset = tPose::Identity;
    clearGraftingMask();
}

tAIAnimCategoryID cRiderAnimBase::getCurrentAnimCategory(tAIAnimSequencerID sequencer) const
{
    if (CurrentAnimID[sequencer] == kAID_Invalid) {
        return kANCAT_None;
    }
    return cAIAnimEventMap::getCategory(CurrentAnimID[sequencer]);
}

// The newest sequence playing on one of the rider's sequencers.
cAnimSequence* cRiderAnimBase::getCurrentAnimSequence(tAIAnimSequencerID sequencer)
{
    return Sequencer[sequencer].getSequence(0);
}

// Turns the orientation offset about the vertical axis.
void cRiderAnimBase::changeHeadingOffset(float heading)
{
    tPose offset;
    offset.P = t4Vector::Origin;
    tquat rotation;
    rotation.setAxisAngle(t4Vector::ZAxis, -heading);
    offset.Q = rotation;
    changeOrientationOffset(offset);
}

// Applies offset on top of the orientation offset of every playing sequence.
void cRiderAnimBase::changeOrientationOffset(const tPose& offset)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        int j = 0;
        if (j < Sequencer[i].NumPlaying) {
            do {
                cAnimSequence* current = Sequencer[i].getSequence(j);
                cAnimSequence* result = Sequencer[i].getSequence(j);
                result->OrientationOffset = offset * current->OrientationOffset;
                j++;
            } while (j < Sequencer[i].NumPlaying);
        }
    }
}

void cRiderAnimBase::changeIsFlipped(bool flipped)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        int j = 0;
        if (j < Sequencer[i].NumPlaying) {
            do {
                Sequencer[i].getSequence(j++)->IsFlipped = flipped;
            } while (j < Sequencer[i].NumPlaying);
        }
    }
}

void cRiderAnimBase::removeAll(tAIAnimSequencerID sequencer)
{
    Sequencer[sequencer].expireAll();
    CurrentAnimID[sequencer] = kAID_Invalid;
}

void cRiderAnimBase::blendOutAll(tAIAnimSequencerID sequencer, float blendTime)
{
    Sequencer[sequencer].removeAllEndTriggers(0x3F);
    Sequencer[sequencer].fadeOutAndExpireAll(blendTime);
    CurrentAnimID[sequencer] = kAID_Invalid;
}

// Starts anim on sequencer, tagging it from the animation file and cross-fading from what was playing. A
// matching sequence still fading out hands its sub-animations and weight to the new one.
tAIAnimID cRiderAnimBase::onInput(cAnimSequencer* sequencer, tAIAnimID anim, tAnimID animID, bool restart,
                                  float blendIn, int priority)
{
    if (blendIn == 0.0f) {
        sequencer->expireAll();
    }
    cAnimSequence* sequence;
    if (cAIAnimEventMap::getUpdateRule(anim) == 2) {
        sequence = sequencer->playAndLoop(anim, animID, 0.0f);
    } else {
        sequence = sequencer->playAndHold(anim, animID, 0.0f);
        if (cAIAnimEventMap::getUpdateRule(anim) == 0 || cAIAnimEventMap::getExpireRule(anim) != 0) {
            sequence->addEndTrigger(63);
        }
    }
    sequence->IsFlipped = IsFlipped;
    sequence->OrientationOffset = OrientationOffset;
    sequence->Mask = GraftingMask;
    sequence->TimeScale = FrameRateFactor;
    sequence->setWeight(1.0f);
    sequence->EndFadeTime = cAIAnimEventMap::getBlendOutTime(anim);
    sequence->Priority = priority;
    int numTags = cAnimDataBase::getAnimDataBase()->getNumTags(animID);
    for (int i = 0; i < numTags; i++) {
        sequence->addTrigger(cAnimDataBase::getAnimDataBase()->getTagTime(animID, i), i);
    }
    if (sequencer->NumPlaying == 1) {
        float emptyBlendIn = cAIAnimEventMap::getEmptySeqrBlendInTime(anim);
        if (emptyBlendIn != 0.0f) {
            sequence->setWeight(0.0f);
            sequence->fadeWeight(1.0f, emptyBlendIn);
        }
    } else if (blendIn != 0.0f) {
        cAnimSequence* match = 0;
        for (int i = 1; i < sequencer->NumPlaying; i++) {
            cAnimSequence* old = sequencer->getSequence(i);
            old->removeEndTrigger(63);
            old->fadeOutAndExpire(blendIn);
            int rule = cAIAnimEventMap::getUpdateRule(anim);
            bool replaceable =
                old->SubAnims[0].AnimID == sequence->SubAnims[0].AnimID || (rule != 0 && rule != 2 && rule != 1);
            if (replaceable) {
                if (old->SequenceID == sequence->SequenceID && old->Mask == sequence->Mask
                    && old->IsFlipped == sequence->IsFlipped
                    && old->OrientationOffset == sequence->OrientationOffset) {
                    match = old;
                }
            }
        }
        if (match != 0 && !restart) {
            for (int j = 0; j < 3; j++) {
                if (match->SubAnims[j].IsActive) {
                    sequence->setSubAnim(j, match->SubAnims[j].AnimID);
                    sequence->setSubAnimTime(j, match->SubAnims[j].Time);
                    sequence->setSubAnimWeight(j, match->SubAnims[j].Weight);
                }
            }
            sequence->setWeight(match->CurrentWeight);
            if (match->CurrentWeight < 1.0f) {
                sequence->fadeWeight(1.0f, blendIn * (1.0f - match->CurrentWeight));
            }
            sequencer->expire(match);
        } else {
            sequence->setWeight(0.0f);
            sequence->fadeWeight(1.0f, blendIn);
        }
    }
    return anim;
}

void cRiderAnimBase::updateAnimation(float timeWarp, bool minimalOnly)
{
    for (int i = 0; i < kSEQR_Num; i++) {
        cAnimSequence* sequence = Sequencer[i].getSequence(0);
        while (sequence) {
            // Read first: the rule may expire the sequence.
            cAnimSequence* next = sequence->Next;
            updateRule(&Sequencer[i], sequence, timeWarp);
            sequence = next;
        }
    }
    setupAnimation(minimalOnly);
}

// A finished sequence and the sequencer that plays it.
struct tExpiredSequence {
    cAnimSequence* Sequence;
    cAnimSequencer* Sequencer;
};

void cRiderAnimBase::expireAnimation()
{
    int numExpired = 0;
    tExpiredSequence expired[32];

    // Collect first: the rules change the play lists.
    for (int i = 0; i < kSEQR_Num; i++) {
        for (cAnimSequence* sequence = Sequencer[i].getSequence(0); sequence; sequence = sequence->Next) {
            if (sequence->isEventSet(0x3F)) { // the end event
                expired[numExpired].Sequence = sequence;
                expired[numExpired].Sequencer = &Sequencer[i];
                numExpired++;
            }
        }
    }
    for (int j = 0; j < numExpired; j++) {
        expireRule(expired[j].Sequencer, expired[j].Sequence);
    }
}

// Gathers every sequencer's blend frames and poses the model with them.
void cRiderAnimBase::setupAnimation(bool minimalOnly)
{
    int numFrames = 0;
    tAnimBlendFrame frames[64];
    for (int i = 0; i < kSEQR_Num; i++) {
        numFrames += Sequencer[i].getAnimBlendFrames(&frames[numFrames], 64 - numFrames);
    }
    AnimModel->blend(numFrames, frames, minimalOnly);
}

tAnimBlendFrame cRiderAnimBase::getAIAnimFrame(tAIAnimID anim, float time, tAnimID animID)
{
    tAnimBlendFrame frames[64];
    cAnimSequencer sequencer;
    sequencer.init();
    if (reinterpret_cast<unsigned int&>(animID) == reinterpret_cast<unsigned int&>(kAnimIDInvalid)) {
        tGameAnimDataID data = mapAIDToGAD(anim);
        animID = cGameAnimMap::TheGameAnimMap->getMap(data);
    }
    onInput(&sequencer, anim, animID, true, 0.0f, 0);
    sequencer.getSequence(0)->setSubAnimTime(0, time);
    sequencer.getAnimBlendFrames(frames, 64);
    sequencer.expireAll();
    return frames[0];
}

float cRiderAnimBase::getAIAnimDuration(tAIAnimID anim) const
{
    tGameAnimDataID id = mapAIDToGAD(anim);
    float duration;
    if (id != kGAD_Invalid) {
        duration = cAnimDataBase::TheAnimDataBase->getLength(cGameAnimMap::TheGameAnimMap->getMap(id));
    } else {
        duration = 0.0f;
    }
    return duration;
}

// The time of a tag of an AI anim's animation: 0 if the anim has no animation, -1 if it lacks the tag.
float cRiderAnimBase::getAIAnimEventTime(tAIAnimID anim, int tag) const
{
    tGameAnimDataID id = mapAIDToGAD(anim);
    if (id == kGAD_Invalid) {
        return 0.0f;
    }
    tAnimID animID = cGameAnimMap::TheGameAnimMap->getMap(id);
    float time;
    if (tag < cAnimDataBase::TheAnimDataBase->getNumTags(animID)) {
        time = cAnimDataBase::TheAnimDataBase->getTagTime(animID, tag);
    } else {
        time = -1.0f;
    }
    return time;
}

// Each sequencer's priority (see docs/unnamed_symbols.md).
extern const int kSequencerPriority[];

// Plays anim on its own sequencer; a negative blend time takes the animation's own.
tAIAnimID cRiderAnimBase::play(tAIAnimID anim, bool restart, float blendTime)
{
    tGameAnimDataID data = mapAIDToGAD(anim);
    if (data == kGAD_Invalid) {
        return kAID_Invalid;
    }
    if (blendTime < 0.0f) {
        blendTime = cAIAnimEventMap::getBlendInTime(anim);
    }
    tAnimID animID = cGameAnimMap::TheGameAnimMap->getMap(data);
    tAIAnimSequencerID sequencer = cAIAnimEventMap::getSequencerID(anim);
    CurrentAnimID[sequencer] =
        onInput(&Sequencer[sequencer], anim, animID, restart, blendTime, kSequencerPriority[sequencer]);
    return CurrentAnimID[sequencer];
}

// Plays a particular animation under an AI anim ID. A negative blendIn uses the anim's own blend-in time.
void cRiderAnimBase::playFromAnimID(tAIAnimID anim, tAnimID animID, float blendIn)
{
    tAIAnimSequencerID sequencer = cAIAnimEventMap::getSequencerID(anim);
    if (blendIn < 0.0f) {
        blendIn = cAIAnimEventMap::getBlendInTime(anim);
    }
    CurrentAnimID[sequencer] = onInput(&Sequencer[sequencer], anim, animID, true, blendIn, kSequencerPriority[sequencer]);
}

tAIAnimID cRiderAnimBase::getCurrentAnimID(tAIAnimSequencerID sequencer) const
{
    return CurrentAnimID[sequencer];
}

float cRiderAnimBase::getCurrentAnimFramePercent(tAIAnimSequencerID sequencer) const
{
    cAnimSequence* sequence = Sequencer[sequencer].getSequence(0);
    return sequence->getTime(0) / sequence->getTotalTime(0);
}

bool cRiderAnimBase::isCurrentAnimEndFlag(tAIAnimSequencerID sequencer) const
{
    return Sequencer[sequencer].getSequence(0)->isEndEventSet();
}

// Replaces the sequence with anim, which takes over its weight and any fade still running.
tAIAnimID cRiderAnimBase::playInto(cAnimSequencer* sequencer, cAnimSequence* sequence, tAIAnimID anim)
{
    float currentWeight = sequence->CurrentWeight;
    float targetWeight = sequence->TargetWeight;
    float weightTimer = sequence->WeightTimer;
    sequencer->expire(sequence);
    play(anim, false, -1.0f);
    cAnimSequence* next = sequencer->getSequence(0);
    next->TargetWeight = currentWeight;
    next->CurrentWeight = currentWeight;
    if (weightTimer != 0.0f) {
        next->fadeWeight(targetWeight, weightTimer);
    }
    return anim;
}

tAIAnimID cRiderAnimBase::playBlendIn(cAnimSequencer* sequencer, cAnimSequence* sequence, tAIAnimID anim)
{
    sequence->clearEvent(63);
    return play(anim, false, -1.0f);
}

// .data/.sdata/.rodata at this point of the file in retail (the linked build takes it from the asm piece).
cAIAnimEventMap* cRiderAnimBase::AIAnimEventMap = 0;

} // namespace ssx::online::ssx3::game
