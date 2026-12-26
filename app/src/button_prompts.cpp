#include "button_prompts.h"

#include <string_view>

namespace ssx::app {
namespace {

using render::PromptButton;

std::string Label(platform::Key key) { return key == platform::Key::Unknown ? std::string() : platform::KeyLabel(key); }

constexpr std::pair<std::string_view, PromptButton> kInputs[] = {
    {"south", PromptButton::South}, {"east", PromptButton::East}, {"west", PromptButton::West}, {"north", PromptButton::North},
    {"left_shoulder", PromptButton::LeftShoulder}, {"right_shoulder", PromptButton::RightShoulder},
    {"left_trigger", PromptButton::LeftTrigger}, {"right_trigger", PromptButton::RightTrigger},
    {"back", PromptButton::Back}, {"start", PromptButton::Start},
    {"up", PromptButton::Up}, {"down", PromptButton::Down}, {"left", PromptButton::Left}, {"right", PromptButton::Right},
};

}  // namespace

render::KeyLabels LabelKeys(const std::vector<std::pair<platform::Key, std::string>>& keys) {
  render::KeyLabels labels;
  const auto of = [&](std::string_view input) {
    for (const auto& [key, name] : keys) {
      if (name == input) return key;
    }
    return platform::Key::Unknown;
  };
  for (const auto& [input, button] : kInputs) labels[static_cast<size_t>(button)] = Label(of(input));

  // Four keys together, for a stick or the whole D-pad.
  const auto four = [&](const std::string& prefix) {
    return Label(of(prefix + "up")) + '\t' + Label(of(prefix + "left")) + '\t' + Label(of(prefix + "down")) + '\t' + Label(of(prefix + "right"));
  };
  labels[static_cast<size_t>(PromptButton::DPad)] = four("");
  labels[static_cast<size_t>(PromptButton::LeftStick)] = four("left_stick_");
  labels[static_cast<size_t>(PromptButton::RightStick)] = four("right_stick_");
  return labels;
}

}  // namespace ssx::app
