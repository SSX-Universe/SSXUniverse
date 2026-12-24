// The interface between the port's two halves of the realcore file system (game/src/realcore/file/ps2/filesys.cpp
// and cdvd.c are left out of the build):
//   - port/game/filesys_queue.cpp: FILESYS_*, the queue of file operations and the added big files;
//   - port/game/filesys_device.cpp: the devices under it, i.e. the unpacked disc files ("cd:", through CDVD_* over
//     port::disc()) and the writable host device ("host0:", and any write to a disc path), which lives under
//     port::save_directory().
#pragma once

namespace port {
namespace filesys {

// Device file handles keep the device in their top byte, as FILEDEV_open's do: 1 the disc (low 24 bits: the
// CDVD_findfile entry number), 2 the host (low 24 bits: a slot of filesys_device.cpp's open-file table, from 1), 3 an
// archive that is a folder (low 24 bits: its number in filesys_device.cpp's list, from 1), which can't be read itself.
enum { kDeviceDisc = 1, kDeviceHost = 2, kDeviceFolder = 3 };
inline bool is_folder(int fh) { return (fh >> 24) == kDeviceFolder; }

// A device file opened by device_open.
struct DeviceFile {
    int fh;     // never 0
    int length; // bytes
    int sector; // first disc sector (FILEDEV_getstartsector), 0 on the host
};

// Opens a plain name (no '|') on its device with FILESYS_open's mode (FILEDEV_open's meanings: mode & 7 is 1 to
// read; on the host 0 opens an existing file to update, 2 opens or creates, 6 creates or truncates). The name is
// resolved as FILEDEV_resolvename does (current device and directory). A disc name opened with mode 2 or 6 is
// created under the save directory instead: the disc is never written. Returns false when there is no such file.
// "x.big" is the folder x when there is one (its length is then 0).
bool device_open(const char* name, int mode, DeviceFile* out);
// Opens a file in such a folder by its name in the archive.
bool member_open(int folder, const char* member, DeviceFile* out);
// Closes a device file (nothing to do for the disc).
void device_close(int fh);
// Read or write size bytes at offset; return the number of bytes moved (-1 on an error). Writes to the disc fail.
int device_read(int fh, int offset, void* data, int size);
int device_write(int fh, int offset, const void* data, int size);
// For the main thread while it has nothing else to do: whether files are being read (or were a moment ago), and
// runs what is queued for a little while. Returns whether there was anything.
bool busy();
bool pump_idle();
// Closes every host file and forgets the disc entries (FILESYS_restore).
void device_restore();

} // namespace filesys
} // namespace port
