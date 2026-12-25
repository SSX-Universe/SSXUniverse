// SSX Tricky's films, natively: an MPEG-2 video decoder standing in for Sony's libmpeg and the PS2's IPU. A copy of
// SSX 3's port's (games/ssx3/port/game/mpeg_video.h), as the films of both are the same kind of stream.
//
// The game's film player (video/ps2videoplayer.cpp) takes EA's MPC files apart itself and drives libmpeg:
// sceMpegCreate with a work area, a callback that feeds the next piece of the video stream (sceMpegAddBs), and
// sceMpegGetPicture for each picture in display order, as 32-bit RGBA macroblocks. This decoder covers what the
// game's movies use (ISO 13818-2 main profile, progressive frame pictures with frame prediction and frame DCT,
// 4:2:0); anything else in a stream is logged once and decoded as far as it goes.
#pragma once

namespace port {
namespace mpeg {

// sceMpegCreate: a decoder for mpeg (the game's sceMpeg object, which keeps a pointer to it), replacing any it had.
void create(void* mpeg);
// The callback the decoder calls (with mpeg, null and arg) when it needs more of the stream; it answers with
// add_stream.
void set_feed(void* mpeg, int (*callback)(void*, void*, void*), void* arg);
// sceMpegAddBs: size bytes of the stream (only valid during the call).
void add_stream(void* mpeg, const void* data, int size);
// sceMpegDelete: the decoder and its pictures go.
void destroy(void* mpeg);
// sceMpegGetPicture: the next picture in display order into out, as 16x16 macroblocks of RGBA (bytes R, G, B, A
// with A 0x80, the PS2's opaque) stored a column of macroblocks at a time, top to bottom, then left to right (how
// the video driver cuts the picture into 16-pixel-wide textures). Leaves out alone at the end of the stream.
void get_picture(void* mpeg, void* out, int macroblocks);
// The film's size in pixels, 0 until its header has been read.
void picture_size(void* mpeg, int* width, int* height);
// sceMpegIsEnd: nonzero once the stream has ended and every picture has been handed out.
int is_end(void* mpeg);

} // namespace mpeg
} // namespace port
