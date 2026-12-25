#pragma once

#include "rider_model.h"
#include "ssx/online/figure.h"

#include <string>

namespace ssx::online::tricky {

// How SSX Tricky takes in a character of another game (Style::AdaptCharacter): their figure is put on the joints of this
// game's rider by the same name, or of one like them, made as long as their own. So they move, ride and sound as that rider
// does, in their own proportions. Which game they are from makes no difference: their anatomy says all there is to know.
bool AdaptGuestCharacter(const std::string& filesDir, online::Character& character, std::string* error);

// The part of it that needs no files. `host` is this game's rider with their joints; those get the guest's proportions, and
// `guest`'s figures these joints.
bool PutOnJoints(const online::Character& host, RiderJoints& joints, online::Character& guest, std::string* error);

}  // namespace ssx::online::tricky
