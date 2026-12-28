#include "ssx/install/kept_files.h"

#include "ssx/platform/filesystem.h"

#include <charconv>
#include <format>
#include <string_view>
#include <vector>

namespace ssx::install {
namespace {

constexpr std::string_view kFirstLine = "SSX Universe unpacked files 1";

// Up to the end of the line, which is taken off `text`.
std::string_view TakeLine(std::string_view& text) {
  const size_t end = std::min(text.find('\n'), text.size());
  const std::string_view line = text.substr(0, end);
  text.remove_prefix(std::min(end + 1, text.size()));
  return line;
}

template <class T>
bool TakeNumber(std::string_view& line, T& out) {
  const auto [p, ec] = std::from_chars(line.data(), line.data() + line.size(), out);
  if (ec != std::errc() || p == line.data() + line.size() || *p != ' ') return false;
  line.remove_prefix(static_cast<size_t>(p - line.data()) + 1);
  return true;
}

}  // namespace

KeptFiles::KeptFiles(std::string listPath, std::string oldFiles, std::string source)
    : listPath_(std::move(listPath)), oldFiles_(std::move(oldFiles)), source_(std::move(source)) {
  std::vector<u8> bytes;
  if (!platform::ReadFile(listPath_, bytes)) return;
  std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  if (TakeLine(text) != kFirstLine || TakeLine(text) != source_) return;
  while (!text.empty()) {
    std::string_view line = TakeLine(text);
    platform::FileStamp stamp;
    if (TakeNumber(line, stamp.size) && TakeNumber(line, stamp.time) && !line.empty()) before_[std::string(line)] = stamp;
  }
}

bool KeptFiles::Keep(const std::string& relative, const std::string& out) {
  const auto it = before_.find(relative);
  if (it == before_.end()) return false;
  const std::string old = platform::JoinPath(oldFiles_, relative);
  if (platform::StampOf(old) != it->second || !platform::LinkFile(old, out)) return false;
  now_[relative] = it->second;
  ++kept_;
  return true;
}

void KeptFiles::Unpacked(const std::string& relative, const std::string& out) {
  if (const auto stamp = platform::StampOf(out)) now_[relative] = *stamp;
}

bool KeptFiles::Save() const {
  std::string text = std::format("{}\n{}\n", kFirstLine, source_);
  for (const auto& [path, stamp] : now_) text += std::format("{} {} {}\n", stamp.size, stamp.time, path);
  return platform::WriteFile(listPath_, text);
}

}  // namespace ssx::install
