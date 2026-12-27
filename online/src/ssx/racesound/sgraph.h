#pragma once

// The songs' player (sgraph.cpp; SSX (2000) declares it where it is used). This file is ours.
#include "soundworld.h"

namespace ssx::online::ssx1::sound {

struct SNDGRAPHHEADER;
int SNDGRAPH_play(SNDGRAPHHEADER* header, const char* name, int leadtime, SNDPLAYOPTS* opts, int requests, int packets,
                  void* buffer, int size);
int SNDGRAPH_overhead(int requests, int packets);
int SNDGRAPH_destroy(int index);
int SNDGRAPH_getstream(int index);
int SNDGRAPH_jump(int index, int node, int mode);
int SNDGRAPH_gotokey(int index, int key);
int SNDGRAPH_setkey(int index, int key);
int SNDGRAPH_setleadtime(int index, int leadtime);
int SNDGRAPH_getplayingnode(int index, int* out);

} // namespace ssx::online::ssx1::sound
