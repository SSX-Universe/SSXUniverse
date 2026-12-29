#pragma once

#include "ssx/core/types.h"

#include <memory>
#include <span>
#include <string>

namespace ssx::platform {

// A line to another program on this machine that waits for others under a name of its own (Windows: \\.\pipe\<name>). It
// reaches no other machine, and whoever has the name may be anybody: tell it nothing secret, and check what it says.
class LocalPipe {
public:
  virtual ~LocalPipe() = default;
  // All of it, within so many seconds; false if not, and then the line is of no more use.
  virtual bool Write(std::span<const u8> bytes, double seconds) = 0;
  virtual bool Read(std::span<u8> bytes, double seconds) = 0;
  // How many bytes can be read at once; below 0 once the other end has gone.
  virtual int Waiting() = 0;
};

// Whether this system has them: Windows only so far.
bool HasLocalPipes();
// Null if nobody waits there.
std::unique_ptr<LocalPipe> OpenLocalPipe(const std::string& name);

}  // namespace ssx::platform
