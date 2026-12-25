#pragma once

#include "ssx/online/tricky/content.h"
#include "ssx/online/ground.h"
#include "ssx/online/route.h"
#include "ssx/online/style.h"

#include <memory>
#include <string>
#include <string_view>

namespace ssx::online::tricky {

// How SSX Tricky plays: its riding, tricks and points. `filesDir` holds the player's unpacked files; without it (the menus ask
// for its event settings before anything is chosen) nobody can ride.
std::unique_ptr<online::Style> MakeOnlineStyle(std::string filesDir = {});

// Holds the riding against a race recorded in the game itself (its test option record_ride=<file>) on the same course with the
// same rider and board, and logs how far apart the two are. False if the file can't be read.
bool CheckRide(const std::string& filesDir, std::string_view characterId, std::string_view outfit, const online::Ground& ground, const online::CourseRoute& route, const std::string& path);

}  // namespace ssx::online::tricky
