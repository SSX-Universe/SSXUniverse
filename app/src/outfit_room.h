#pragma once

#include "dressing_stage.h"
#include "look_controls.h"
#include "ssx/launcher/outfit_screen.h"
#include "ssx/online/content.h"
#include "ssx/online/figure_picture.h"

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// What an OutfitRoom opens with. Only the first four are needed: it reads the rest itself if that isn't there.
struct OutfitParts {
  std::unique_ptr<online::Content> content;
  std::unique_ptr<online::Wardrobe> wardrobe;
  std::string characterId, name;
  online::Character character;  // in the wardrobe's outfit, with `standing`
  std::unique_ptr<online::Standing> standing;
  std::unique_ptr<online::DressingRoom> room;
  std::optional<online::Wardrobe::Shown> shown = {};  // only what is on these is to be chosen, and what isn't can't be seen
  bool withoutBoard = false;  // to choose what is painted: one piece, and boards aren't part of an outfit
};

// Reads that while the player is still in the lobby, for whom they are on, as a hard disk can take seconds over it.
class OutfitsAhead {
public:
  ~OutfitsAhead();  // waits for what is still being read
  // Every frame in the lobby, with whom the player is on and what they wear. Begins once they have stayed a moment.
  // `ownScreen`: whether their own game's screen will be needed.
  void Update(const std::string& characterId, const std::string& outfit, bool ownScreen, const std::function<std::unique_ptr<online::Content>(const std::string& gameId)>& contentOf, float dt);
  // What was read, if that is all of it; then it is gone from here.
  std::optional<OutfitParts> Take(const std::string& characterId, const std::string& outfit);
  void Clear() { ready_.reset(), have_ = {}, want_ = {}; }

private:
  struct Which {
    std::string characterId, outfit;
    bool ownScreen = false;
    bool operator==(const Which&) const = default;
  };
  void Finish();
  Which want_, have_;  // `have_`: what `ready_` is, or is being read, or couldn't be
  float waited_ = 0.0f;
  std::optional<OutfitParts> ready_;
  // The thread's until `done_`.
  std::thread thread_;
  std::atomic<bool> done_{false};
  OutfitParts reading_;
};

// Where a character is dressed for SSX Online: what their game has for them, for the launcher's screen, and them standing
// there in it. Each change loads on a thread of its own, with the last outfit shown until then.
// LookControls turns them.
class OutfitRoom final : public launcher::OutfitSource {
public:
  OutfitRoom(rhi::Device& device, OutfitParts parts);
  ~OutfitRoom() override;  // waits for what is still loading

  // The player's choice of button pictures, for its game's screen. They have to outlive it.
  void SetButtons(render::ButtonImages* buttons) { buttons_ = buttons; }
  // Whether they are dressed on their own game's screen, if it has one, or on the launcher's plain one. May change at any time.
  void SetOwnScreen(bool own) { ownWanted_ = own; }
  // How much of what they can become they have in the event that is chosen, for the screens that show it (Style::Abilities).
  void SetAbilities(float share) { abilities_ = share; }
  void OnEvent(const platform::Event& event) { controls_.OnEvent(event); }
  void Update(float dt);
  // Draws them, outside any render pass, after the launcher's screen has said how large.
  void Draw(rhi::CommandList& cl, const Rect& screen);
  // Whether that is all over the backbuffer, under the launcher's screen: the stage of their own game's screen for this.
  bool FillsScreen() const { return stagePainted_; }
  const std::string& CharacterId() const { return characterId_; }
  std::string Outfit() const { return wardrobe_->Outfit(); }

  const std::string& Name() const override { return name_; }
  const std::vector<Row>& List(int id) override;
  bool Press(int id) override;
  bool CanReset() const override { return !withoutBoard_ || shownOnly_; }
  void Reset() override;
  const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int openList, int row) override;
  bool Chosen() const override { return chosen_; }
  bool Changing() const override { return worn_ != shown_ && !failed_; }
  bool HasStage() const { return dressed_ && dressed_->HasStage(); }
  Own OwnScreen() const override { return failed_ || !ownWanted_ || !canStage_ ? Own::None : dressed_ ? Own::There : Own::Coming; }
  const std::vector<Spot>& DrawOwn(render::Canvas& canvas, Vec2 screen, int openList, int row) override;
  bool OneByOne(int list) const override { return dressed_ && dressed_->OneByOne(list); }

private:
  void LoadOutfit();
  void LoadRoom();
  void TakeOutfit();
  void TakeRoom();

  rhi::Device& device_;
  render::ButtonImages* buttons_ = nullptr;
  std::unique_ptr<online::Content> content_;
  std::unique_ptr<online::Wardrobe> wardrobe_;
  std::string characterId_, name_;
  std::vector<render::CanvasImage> pictures_;
  std::optional<online::Wardrobe::Shown> shownOnly_;
  std::vector<Row> rows_;
  int listed_ = 0;
  bool listedOnce_ = false;

  std::string worn_, shown_;  // chosen, and on them
  bool failed_ = false, withoutBoard_ = false, chosen_ = false;
  online::FigurePicture figure_;
  bool canDraw_ = false, asked_ = false;
  render::CanvasImage picture_;
  online::Character character_;
  std::unique_ptr<online::Standing> standing_;
  LookControls controls_;

  // Their own game's screen, if it has one and it can be shown.
  float abilities_ = 1.0f;
  bool ownWanted_ = true, canStage_ = false;
  std::unique_ptr<DressingStage> dressed_;
  bool stageAsked_ = false, stagePainted_ = false;

  // Both are read at the same time, as a disk can take long over either. What is a loader's is so until it says `done`.
  struct Loader {
    std::thread thread;
    std::atomic<bool> done{false};
    std::string error;
    bool Finished() const { return thread.joinable() && done; }
  };
  Loader outfitLoader_, roomLoader_;
  std::string loading_;
  online::Character nextCharacter_;
  std::unique_ptr<online::Standing> nextStanding_;
  std::unique_ptr<online::DressingRoom> nextRoom_;
};

}  // namespace ssx::app
