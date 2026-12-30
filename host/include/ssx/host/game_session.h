#pragma once

#include "ssx/host/gfx_player.h"
#include "ssx/host/host_api.h"
#include "ssx/rhi/device.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ssx::host {

struct GameLaunch {
  std::string modulePath;    // the module's library
  std::string installDir;    // the installed version's folder, ending in a separator
  std::string saveDir;       // where the game may write, ending in a separator; the game creates it when it does
  std::string memoryCardDir; // its console's memory cards, shared with that console's other games, ending in a separator
  std::vector<std::pair<std::string, std::string>> options;  // the game's options as saved (key, value)
  std::string modList;                                        // the list of what mods change (the host API's mod_list), or empty
  std::vector<std::string> args;                              // passed to the module's run after argument 0
};

// A game module running on a thread of its own inside the launcher's process and window (ROADMAP Phase 6,
// docs/adr/0005-decomp-integration.md). The game hands over a frame at a time; the main thread plays it through
// the RHI (GfxPlayer) and draws the picture. Leaving a game (Stop) unloads its module, so each launch starts afresh.
class GameSession {
public:
  explicit GameSession(GfxPlayer& player);
  ~GameSession();
  GameSession(const GameSession&) = delete;
  GameSession& operator=(const GameSession&) = delete;

  // Loads the module and starts its thread. False (with the reason logged) when it cannot start.
  bool Start(const GameLaunch& launch);

  // Main thread, once a frame, outside a render pass: plays the frame the game handed over, if there is one, and
  // lets the game go on. Returns true when a frame was played.
  bool Update(rhi::CommandList& cl);

  // Main thread: waits up to `seconds` for the game to hand over a frame, so the old picture isn't drawn over and over
  // in the meantime. Returns true when there is one for Update.
  bool WaitForFrame(double seconds);

  // Controller state for player 0, 1, ... (connected false: no controller there).
  void SetPad(int player, const SsxPadState& state, bool connected);

  // How the game wants a player's controller to shake now: the strong motor and the weak one, 0..1. Nothing while paused.
  struct Motors {
    float low = 0.0f, high = 0.0f;
    bool operator==(const Motors&) const = default;
  };
  Motors Rumble(int player) const;

  // Ends the game and unloads its module, waiting for it. False when the game would not end in time: it still runs,
  // and the only way out is to end the process.
  bool Stop(double timeoutSeconds);
  // The module's run function returned, with this code.
  bool Finished() const;
  int ExitCode() const;

  // Paused: frames the game hands over wait (so the game stops at its next present) and its sound stops where it
  // is. The last picture stays on show.
  void SetPaused(bool paused);
  bool Paused() const;

  // The game's cheats and test tools (its module's list), for the in-game menu. Get and set them only while paused.
  struct Cheat {
    std::string key;
    std::string label;
    std::string note;
    bool toggle = false;
    bool menuRow = false;              // a button on the menu itself; its value is whether it can be used now
    std::vector<std::string> choices;  // a choice: its labels (else empty)
    std::string category;              // the heading it is listed under, or empty
  };
  std::vector<Cheat> Cheats() const;
  int GetCheat(const std::string& key) const;
  void SetCheat(const std::string& key, int value);

  // The game's options as they are now (the player changed them in the in-game menu's settings): the module reads
  // them through the host API's option call.
  void SetOptions(const std::vector<std::pair<std::string, std::string>>& options);

  // Linear volume of the game's sound, 0..1.
  void SetVolume(float volume);
  // The player's volumes for kinds of sound, 0..1 and without the one above, for the game's sound_volume.
  void SetSoundVolumes(float music, float effects, float voice);

  // Whether the game has asked for the in-game menu (its open_menu) since the last call.
  bool TakeMenuRequest();

  // What the player is doing in the game, in its words (its set_activity); empty: it hasn't said.
  std::string Activity() const;

  // Whether the game should time what it does, for its timings_wanted, and what its frames since the last call took (its
  // frame_timings); empty when it doesn't say.
  struct Timing {
    std::string name;
    double ms = 0.0;
    u32 times = 0;
    bool inside = false;  // a piece of the others
  };
  void SetTimingsWanted(bool wanted);
  std::vector<Timing> TakeTimings();

  // Whether the frame that Update will play next is one the game wants kept as a picture (its save_picture).
  bool PicturePending() const;

  // The shape the picture is shown in (width / height), for the game's display_aspect.
  void SetDisplayAspect(float aspect);

  // The frame rate the player asked for, for the game's frame_rate.
  void SetFrameRate(int rate);
  // Whether the game should draw as often as it can as well, for its frame_rate_unlimited.
  void SetFrameRateUnlimited(bool unlimited);
  // How many times its own size a frame is drawn (GfxPlayer::SetRenderScale), for the game's render_scale.
  void SetRenderScale(int scale);

  // Draws a button's picture (SsxPromptButton) for the game's button_picture; false when there is none. Called on the
  // game's threads, so it may only use what is its own. None at all: the game shows its own pictures.
  using ButtonPainter = std::function<bool(int button, u32 width, u32 height, u8* rgba)>;
  void SetButtonPainter(ButtonPainter painter);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace ssx::host
