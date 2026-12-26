// Sony's SDK calls with nothing to do natively, after SSX 3's port (games/ssx3/port/game/sdk_misc.cpp).
#include <stdarg.h>
#include <string.h>

#include "../core/log.h"
#include "mpeg_video.h"

extern "C" {

// sceDmaGetChan: the VU0 patch tessellator keeps its DMA channel (cPatchTessellator::open). It only sends through it
// on the PS2; the port tessellates natively (TODO(step 2), SSX 3's graphics_patch.cpp), so any non-null channel does.
void* sceDmaGetChan(int id)
{
    static unsigned char channels[10][0x40];
    return id >= 0 && id < 10 ? channels[id] : nullptr;
}

// sceGsSyncPath: waits for the paths to the GS to drain; nothing is in flight here.
int sceGsSyncPath(int mode, unsigned short timeout)
{
    (void)mode;
    (void)timeout;
    return 0;
}

// The films' MPEG-2 video, decoded natively (mpeg_video.cpp) in place of libmpeg and the IPU.
void sceMpegInit(void) {}
int sceMpegCreate(void* mpeg, void* work, int size)
{
    (void)work;
    (void)size;
    port::mpeg::create(mpeg);
    return 0;
}
int sceMpegDelete(void* mpeg)
{
    port::mpeg::destroy(mpeg);
    return 0;
}
// Type 1 is the callback for more of the stream, the only one the film player sets.
void* sceMpegAddCallback(void* mpeg, int type, int (*callback)(void*, void*, void*), void* data)
{
    if (type == 1) {
        port::mpeg::set_feed(mpeg, callback, data);
    }
    return nullptr;
}
int sceMpegAddBs(void* mpeg, void* data, int size)
{
    port::mpeg::add_stream(mpeg, data, size);
    return size;
}
int sceMpegGetPicture(void* mpeg, void* picture, int macroblocks)
{
    port::mpeg::get_picture(mpeg, picture, macroblocks);
    int* size = static_cast<int*>(mpeg); // the object starts with the picture's width and height (tMpeg)
    port::mpeg::picture_size(mpeg, &size[0], &size[1]);
    return 0;
}
int sceMpegIsEnd(void* mpeg)
{
    return port::mpeg::is_end(mpeg);
}

// The debug link to a development kit (DECI2): there is none, so it can't be opened.
typedef void (*tDeci2Handler)(int event, int param, void* context);
int ps2sdk__sceDeci2Open(unsigned short protocol, void* context, tDeci2Handler handler)
{
    (void)protocol;
    (void)context;
    (void)handler;
    return -1;
}
int sceDeci2ReqSend(int socket, char destination)
{
    (void)socket;
    (void)destination;
    return -1;
}
int sceDeci2ExSend(int socket, void* data, unsigned short size)
{
    (void)socket;
    (void)data;
    (void)size;
    return -1;
}
int sceDeci2ExRecv(int socket, void* data, unsigned short size)
{
    (void)socket;
    (void)data;
    (void)size;
    return -1;
}

// The "host0:" device: files on a development kit's PC. There is no such PC, so nothing opens; the game's file system
// reads the disc's files (cdvd_native.cpp).
int sceOpen(const char* name, int flags, ...)
{
    PORT_LOGW("host file %s (flags %x) is not available", name ? name : "", flags);
    return -1;
}
int sceLseek(int fd, int offset, int whence)
{
    (void)fd;
    (void)offset;
    (void)whence;
    return -1;
}
int sceClose(int fd)
{
    (void)fd;
    return -1;
}
int sceRead(int fd, void* data, int size) // sceRead
{
    (void)fd;
    (void)data;
    (void)size;
    return -1;
}
int sceWrite(int fd, const void* data, int size)
{
    (void)fd;
    (void)data;
    (void)size;
    return -1;
}

} // extern "C"
