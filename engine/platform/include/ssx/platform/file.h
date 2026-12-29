#pragma once

#include "ssx/core/types.h"

#include <memory>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

namespace ssx::platform {

// Random-access reader for large files (disc images are several GB). Paths are UTF-8.
class FileReader {
public:
  FileReader();
  ~FileReader();
  FileReader(const FileReader&) = delete;
  FileReader& operator=(const FileReader&) = delete;

  bool Open(const std::string& path);
  void Close();
  bool IsOpen() const;
  u64 Size() const { return size_; }
  // Reads exactly `size` bytes at `offset`. False on a short read or error.
  bool ReadAt(u64 offset, void* dst, size_t size);

private:
  friend bool OpenOpticalDevice(FileReader& reader, const std::string& devicePath);
  struct Impl;
  std::unique_ptr<Impl> impl_;
  u64 size_ = 0;
};

// Sequential writer for large files.
class FileWriter {
public:
  FileWriter();
  ~FileWriter();
  FileWriter(const FileWriter&) = delete;
  FileWriter& operator=(const FileWriter&) = delete;

  // Creates or truncates the file (and its parent folders).
  bool Open(const std::string& path);
  bool Write(const void* data, size_t size);
  // Hands everything over to the system, so that it is in the file even if the program dies.
  bool Flush();
  // Flushes and closes. False if any write or the flush failed.
  bool Close();

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

bool PathExists(const std::string& path);
bool IsDirectory(const std::string& path);
bool CreateDirectories(const std::string& path);
// What is in a folder: one level, in no particular order. Empty if it isn't a folder.
struct DirectoryEntry {
  std::string name;  // UTF-8, without the folder
  bool isDirectory = false;
  u64 size = 0;           // files only
  i64 modifiedUnix = 0;   // seconds since 1970 (UTC)
};
std::vector<DirectoryEntry> ListDirectory(const std::string& path);
// How big a file is and when it was last written, as finely as the file system has it: enough to see that it changed. The time
// means nothing by itself. Nothing if there is no such file.
struct FileStamp {
  u64 size = 0;
  i64 time = 0;
  bool operator==(const FileStamp&) const = default;
};
std::optional<FileStamp> StampOf(const std::string& path);
// Makes `to` (and its parent folders) another name of the file `from`, on the same volume, without copying it. False if `to`
// exists, or where the file system can't.
bool LinkFile(const std::string& from, const std::string& to);
// Copies a file or a whole folder tree to `to`, replacing what is there. True if all of it was copied.
bool CopyPath(const std::string& from, const std::string& to);
// Removes a file or a whole folder tree. True if it is gone afterwards.
bool RemovePath(const std::string& path);
// The same, but gives up between two files once `stop` is set: thousands of files can take a hard disk minutes.
bool RemovePath(const std::string& path, const std::atomic<bool>& stop);
// Removes a folder only if it is empty. True if it was removed.
bool RemoveEmptyDirectory(const std::string& path);
// Renames a file or folder, replacing an existing file target.
bool RenamePath(const std::string& from, const std::string& to);
// Waits until what was written to a file is on the disk itself, for what has to outlast a power cut. True if it is.
bool SyncFile(const std::string& path);
// Bytes available to this user on the volume holding `path` (or its nearest existing parent).
u64 FreeDiskSpace(const std::string& path);
// File name part of a path ("SSX 3 (NTSC).iso").
std::string FileName(const std::string& path);

// Per-user folder for large, machine-local data such as the game library, with a trailing
// separator. On Windows this is under %LOCALAPPDATA% so it does not roam. Created if missing.
std::string GetLocalDataPath();

// An optical drive and what is in it.
struct OpticalDrive {
  std::string root;         // mounted filesystem root, e.g. "E:\\"
  std::string devicePath;   // raw device for imaging, e.g. "\\\\.\\E:"
  bool hasMedia = false;
  bool timedOut = false;    // the drive did not answer the media check in time
  std::string volumeLabel;  // empty if no media
};

// Lists optical drives without touching them (fast; hasMedia/volumeLabel are not filled in).
std::vector<OpticalDrive> ListOpticalDrives();

// Asks the drive whether a disc is in it and fills hasMedia/volumeLabel. Gives up after about
// two seconds (timedOut). Still call it off the UI thread.
void ProbeOpticalDrive(OpticalDrive& drive);

// Opens an optical drive's raw device for normal sequential reads (no copy-protection
// handling). Size() is the readable length of the disc.
bool OpenOpticalDevice(FileReader& reader, const std::string& devicePath);

}  // namespace ssx::platform
