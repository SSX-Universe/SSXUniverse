#pragma once

#include "ssx/core/image.h"

#include <span>
#include <string>
#include <vector>

namespace ssx::online::tricky {

inline constexpr float kFilmPerSecond = 15.0f;

// The name of the film that runs on a course's screens over and over (cMovieNode::openMovie). `venue`: the game's number of
// the course (world/venue.h).
std::string FilmOf(int venue);
// One of the game's films (DATA/VIDEO/<name>.SSS), picture by picture; none if it can't be read.
std::vector<Image> ReadFilm(const std::string& filesDir, const std::string& name);
// The same from what is in such a file.
std::vector<Image> DecodeFilm(std::span<const u8> file);

}  // namespace ssx::online::tricky
