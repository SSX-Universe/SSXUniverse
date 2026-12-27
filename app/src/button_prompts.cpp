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

PadPictures PicturesOf(const std::vector<std::pair<platform::PadInput, platform::PadInput>>& played) {
  using platform::PadInput;
  PadPictures pictures;
  for (size_t i = 0; i < pictures.size(); ++i) pictures[i] = static_cast<PromptButton>(i);
  const auto playing = [&](PadInput input) {
    for (const auto& [by, what] : played) {
      if (what == input) return by;
    }
    return input;
  };
  for (int i = static_cast<int>(PadInput::South); i <= static_cast<int>(PadInput::Right); ++i) {
    const auto input = static_cast<PadInput>(i);
    if (input == PadInput::LeftStickPress || input == PadInput::RightStickPress) continue;  // no pictures of their own
    pictures[static_cast<size_t>(render::PromptButtonOf(input))] = render::PromptButtonOf(playing(input));
  }
  // A whole stick or D-pad, if all four ways of it have gone to another.
  const auto group = [&](PadInput up, PromptButton whole) {
    int left = 0, right = 0, pad = 0;
    for (int way = 0; way < 4; ++way) {
      const PromptButton by = render::PromptButtonOf(playing(static_cast<PadInput>(static_cast<int>(up) + way)));
      left += by == PromptButton::LeftStick, right += by == PromptButton::RightStick;
      pad += by >= PromptButton::Up && by <= PromptButton::Right;
    }
    if (left == 4 || right == 4 || pad == 4) pictures[static_cast<size_t>(whole)] = left == 4 ? PromptButton::LeftStick : right == 4 ? PromptButton::RightStick : PromptButton::DPad;
  };
  group(PadInput::Up, PromptButton::DPad);
  group(PadInput::LeftStickUp, PromptButton::LeftStick);
  group(PadInput::RightStickUp, PromptButton::RightStick);
  return pictures;
}

}  // namespace ssx::app
