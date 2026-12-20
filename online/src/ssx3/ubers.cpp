#include "ubers.h"

#include "be/beintbagt.h"

#include <charconv>
#include <format>

namespace ssx::online::ssx3 {
namespace {

constexpr int kFirstToChoose = 2;  // of a grab's ubers; the two before are riders' own (initDefaultUberVariants)

std::string Trimmed(const char* name) {
  std::string text = name ? name : "";
  while (!text.empty() && text.back() == ' ') text.pop_back();
  return text;
}

}  // namespace

const std::vector<int>& UberGrabs() {
  static const std::vector<int> all = [] {
    std::vector<int> grabs;
    for (int i = 0; i < static_cast<int>(UberChoices::kGrabs); ++i) {
      if (game::kGrabDB[i].numUbers > kFirstToChoose) grabs.push_back(i);
    }
    return grabs;
  }();
  return all;
}

std::string GrabName(int grab) { return Trimmed(game::getGrabTrickName(game::kGrabDB[grab].Unknown04)); }

std::vector<UberName> UbersFor(int grab) {
  std::vector<UberName> all;
  for (int i = kFirstToChoose; i < game::kGrabDB[grab].numUbers; ++i) all.push_back({i, Trimmed(game::getGrabTrickName(game::kGrabDB[grab].UberVars[i].Name))});
  return all;
}

bool IsUber(int grab, int variant) {
  return grab >= 0 && grab < static_cast<int>(UberChoices::kGrabs) && variant >= kFirstToChoose && variant < game::kGrabDB[grab].numUbers;
}

int ChosenUber(int rider, const UberChoices& choices, int grab) {
  if (const int chosen = choices.second[static_cast<size_t>(grab)]; IsUber(grab, chosen)) return chosen;
  game::tBEBAGTData data{};
  game::initDefaultUberVariants(rider, &data);
  return data.Slots[grab].UberVar[1];
}

UberChoices TakeUbers(std::string_view& outfit) {
  UberChoices choices;
  std::string_view text = outfit.substr(std::min(outfit.find('~'), outfit.size()));
  outfit.remove_suffix(text.size());
  while (!text.empty()) {
    text.remove_prefix(1);
    const std::string_view one = text.substr(0, text.find('~'));
    text.remove_prefix(one.size());
    int grab = -1, variant = -1;
    const char* const end = one.data() + one.size();
    const auto first = std::from_chars(one.data(), end, grab);
    if (first.ec != std::errc() || first.ptr == end || *first.ptr != '.') continue;
    const auto second = std::from_chars(first.ptr + 1, end, variant);
    if (second.ec == std::errc() && second.ptr == end && IsUber(grab, variant)) choices.second[static_cast<size_t>(grab)] = static_cast<i8>(variant);
  }
  return choices;
}

std::string UbersText(const UberChoices& choices) {
  std::string text;
  for (size_t i = 0; i < choices.second.size(); ++i) {
    if (choices.second[i] >= 0) text += std::format("~{}.{}", i, choices.second[i]);
  }
  return text;
}

}  // namespace ssx::online::ssx3
