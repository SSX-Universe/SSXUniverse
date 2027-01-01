#pragma once

#include "ssx/launcher/join_screen.h"
#include "ssx/online/options.h"

#include <utility>

namespace ssx::app {

// The launcher's list of events, and what each is to the engine.
inline online::EventRules RulesOf(launcher::EventType type, online::EventChoices choices) {
  using launcher::EventType;
  return {type == EventType::Knockdown ? online::EventKind::Knockdown : type == EventType::Freeride ? online::EventKind::Freeride : type == EventType::TimeChallenge ? online::EventKind::TimeChallenge : launcher::ByPoints(type) ? online::EventKind::Slopestyle : online::EventKind::Race, std::move(choices),
          type == EventType::MirrorRace || type == EventType::MirrorSlopestyle};
}

inline launcher::EventType TypeOf(online::EventKind kind, bool mirrored) {
  using launcher::EventType;
  if (kind == online::EventKind::Freeride) return EventType::Freeride;
  if (kind == online::EventKind::Knockdown) return EventType::Knockdown;
  if (kind == online::EventKind::TimeChallenge) return EventType::TimeChallenge;
  if (kind == online::EventKind::Slopestyle) return mirrored ? EventType::MirrorSlopestyle : EventType::Slopestyle;
  return mirrored ? EventType::MirrorRace : EventType::Race;
}

}  // namespace ssx::app
