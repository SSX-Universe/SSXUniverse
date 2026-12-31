#include "updater.h"

#include "ssx/core/log.h"
#include "ssx/platform/file.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/http.h"
#include "ssx/platform/process.h"

#include <algorithm>
#include <format>

namespace ssx::app {

std::string UpdatePlatform() {
#if defined(_WIN64) && defined(_M_X64)
  return "windows-x64";
#elif defined(__linux__) && defined(__x86_64__) && !defined(__ANDROID__)
  return platform::GetAppImagePath().empty() ? "" : "linux-x64";  // a build that somebody made for themselves stays as it is
#else
  return {};
#endif
}

std::string Updater::FolderOf(const std::string& program) {
  const size_t slash = program.find_last_of("/\\");
  return slash == std::string::npos ? std::string(".") : program.substr(0, slash);
}

void Updater::Run(void (Updater::*work)()) {
  if (thread_.joinable()) thread_.join();
  stop_ = false;
  thread_ = std::thread([this, work] { (this->*work)(); });
}

void Updater::Check() {
  if (state_ == State::Checking || state_ == State::Downloading || state_ == State::Ready || UpdatePlatform().empty()) return;
  state_ = State::Checking;
  Run(&Updater::DoCheck);
}

void Updater::Download() {
  if (state_ != State::Found) return;
  got_ = 0;
  checking_ = false;
  state_ = State::Downloading;
  Run(&Updater::DoDownload);
}

void Updater::Stop() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
  if (state_ == State::Ready) install::DropUpdate(FolderOf(setup_.program));
  if (state_ == State::Ready || state_ == State::Downloading || state_ == State::Failed) state_ = info_.version.empty() ? State::Idle : State::Found;
}

std::string Updater::Doing() const {
  if (checking_) return "Checking it";
  constexpr double kMegabyte = 1024.0 * 1024.0;
  return std::format("{:.1f} of {:.1f} MB", static_cast<double>(got_.load()) / kMegabyte, static_cast<double>(info_.size) / kMegabyte);
}

std::string Updater::Error() const {
  const std::lock_guard lock(mutex_);
  return error_;
}

void Updater::Fail(std::string error) {
  log::Warn("Update: {}", error);
  {
    const std::lock_guard lock(mutex_);
    error_ = std::move(error);
  }
  state_ = State::Failed;
}

void Updater::DoCheck() {
  std::string json, signature, error;
  const auto fetch = [&](const char* name, std::string& out, u64 most) {
    const platform::HttpRules rules{.most = most, .thisMachine = setup_.thisMachine, .stop = &stop_};
    return platform::HttpGet(setup_.from + name, rules, [&](const void* data, size_t size) { return out.append(static_cast<const char*>(data), size), true; }, error);
  };
  if (!fetch("update.json", json, install::kMostUpdateText) || !fetch("update.json.sig", signature, 1024)) return Fail("No word of new versions: " + error);
  if (!install::SignedUpdate(json, signature, setup_.keys)) return Fail("What the server says about new versions isn't signed by us");
  install::UpdateInfo info;
  if (!install::ReadUpdate(json, UpdatePlatform(), setup_.channel, info, error)) return Fail("What the server says about new versions can't be used: " + error);
  const auto running = install::ParseVersion(setup_.running);
  if (!running || info.number <= *running) {
    log::Info("Update: {} is out, and this is {}", info.version, setup_.running);
    state_ = State::UpToDate;
    return;
  }
  log::Info("Update: version {} is out, and this is {}", info.version, setup_.running);
  info_ = std::move(info);
  state_ = State::Found;
}

void Updater::DoDownload() {
  const std::string folder = FolderOf(setup_.program), zip = platform::JoinPath(install::UpdateFolder(folder), "package.zip");
  std::string error;
  const auto give = [&](std::string why) {
    install::DropUpdate(folder);
    Fail(std::move(why));
  };
  // Whoever has renamed the program would get a second one beside it.
  const std::string program = platform::FileName(setup_.program);
  // An AppImage is all there is, so it can have any name: it keeps the one it has, which Steam and the like start it by.
  if (info_.OneFile()) {
    if (!install::UpdatePath(program)) return give("Its file has a name that updates can't deal with. Give it a plain one");
    info_.files[0].path = program;
  }
  if (std::none_of(info_.files.begin(), info_.files.end(), [&](const install::UpdateFile& f) { return f.path == program; })) return give(std::format("The program is called {} here, which the update doesn't know", program));
  install::DropUpdate(folder);
  u64 unpacked = 0;
  for (const install::UpdateFile& f : info_.files) unpacked += f.size;
  if (platform::FreeDiskSpace(folder) < info_.size + unpacked + (16u << 20)) return give("There isn't enough room on the disk");
  {
    platform::FileWriter file;
    if (!file.Open(zip)) return give("SSX Universe can't write to the folder it is in");
    const platform::HttpRules rules{.most = info_.size, .thisMachine = setup_.thisMachine, .stop = &stop_};
    const bool whole = platform::HttpGet(info_.url, rules, [&](const void* data, size_t size) { return got_ += size, file.Write(data, size); }, error);
    if (!file.Close() || !whole) return give(error.empty() ? "The download couldn't be written" : error);
  }
  checking_ = true;
  if (!install::UnpackUpdate(zip, info_, folder, stop_, error)) return give(error);
  platform::RemovePath(zip);
  // The new program has to start on this machine before the old one makes way for it.
  const std::string fresh = platform::JoinPath(platform::JoinPath(install::UpdateFolder(folder), "new"), program);
  platform::MakeExecutable(fresh);
  if (const auto code = platform::RunProcess(fresh, {"--is-version=" + info_.version}, 30.0); code != 0) return give("The new version doesn't start on this computer");
  if (stop_) return give("Stopped");
  log::Info("Update: version {} is here and checked", info_.version);
  state_ = State::Ready;
}

bool Updater::Swap(std::string& error) {
  if (state_ != State::Ready) return false;
  if (platform::CountProcesses(setup_.program) > 1) return error = "SSX Universe is open more than once. Close the others first.", false;
  if (!install::SwapUpdate(info_, setup_.running, platform::FileName(setup_.program), FolderOf(setup_.program), error)) return false;
  log::Info("Update: version {} is in place", info_.version);
  state_ = State::Idle;
  return true;
}

}  // namespace ssx::app
