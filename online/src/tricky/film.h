#pragma once

#include "ssx/core/image.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::online::tricky {

inline constexpr float kFilmPerSecond = 15.0f;

// The film that runs on a course's screens over and over (cMovieNode::openMovie), picture by picture; none if it can't be
// read. `venue`: the game's number of the course (world/venue.h).
std::vector<Image> ReadFilm(const std::string& filesDir, int venue);
// The same from what is in such a file.
std::vector<Image> DecodeFilm(std::span<const u8> file);

}  // namespace ssx::online::tricky
