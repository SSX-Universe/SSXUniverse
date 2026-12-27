#pragma once

// The files that this game's sound code goes through by the offsets in them are checked here first, since it trusts them. This file
// is ours.
namespace ssx::online::ssx1::sound {

bool ValidSongGraph(const void* data, int size);   // a .mpf (sgraph.cpp)
bool ValidEventFile(const void* data, int size);   // the speech's event.dat (spchevnt.cpp, spchpick.cpp, spchrule.cpp)
bool ValidSpeechBank(const void* data, int size);  // the .hdr of a bank of speech (spchbank.cpp, spchsamp.cpp)

} // namespace ssx::online::ssx1::sound
