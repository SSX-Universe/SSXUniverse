#pragma once

#include "ssx/install/update.h"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// Looks for a newer version of SSX Universe and gets it, on a thread of its own (docs/adr/0011-self-update.md). It only ever
// does what it is asked: Check, then Download once the player wants it, then Swap.
class Updater {
public:
  struct Setup {
    std::string from;                          // the address that update.json and update.json.sig are at, with a '/' at its end
    std::vector<install::UpdateKey> keys;      // whoever signs updates
    bool thisMachine = false;                  // `from` may be on this machine, without https (testing)
    std::string channel;
    std::string running;                       // this version
    std::string program;                       // the path of the running program
  };
  enum class State { Idle, Checking, UpToDate, Found, Downloading, Ready, Failed };

  explicit Updater(Setup setup) : setup_(std::move(setup)) {}
  ~Updater() { Stop(); }

  void Check();
  void Download();
  void Stop();  // and what was downloaded goes; an update that was found can be downloaded again

  State Now() const { return state_; }
  const install::UpdateInfo& Info() const { return info_; }  // once Found; no version before
  std::string Doing() const;   // while Downloading, for the player
  std::string Error() const;   // once Failed
  // Puts the update in place. The program is then to be started again. False with why not, and nothing has changed.
  bool Swap(std::string& error);

  static std::string FolderOf(const std::string& program);

private:
  void Run(void (Updater::*work)());
  void DoCheck();
  void DoDownload();
  void Fail(std::string error);

  Setup setup_;
  std::thread thread_;
  std::atomic<State> state_{State::Idle};
  std::atomic<bool> stop_{false};
  std::atomic<u64> got_{0};
  std::atomic<bool> checking_{false};  // the download is here and is looked over
  install::UpdateInfo info_;           // the thread's until Found
  mutable std::mutex mutex_;
  std::string error_;
};

// The platform a release's package has to be for; empty where updates aren't put in by the program itself.
std::string UpdatePlatform();

}  // namespace ssx::app
