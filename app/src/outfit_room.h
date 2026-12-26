#pragma once

#include "dressing_stage.h"
#include "ssx/launcher/outfit_screen.h"
#include "ssx/online/content.h"
#include "ssx/online/figure_picture.h"
#include "ssx/platform/event.h"

#include <atomic>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// Where a character is dressed for SSX Online: what their game has for them, for the launcher's screen, and them standing
// there in it. Each change loads on a thread of its own, with the last outfit shown until then.
// The right stick, A and D or dragging with the mouse turns them; the shoulder buttons, Q and E or the wheel over them
// bring them closer, and then the right stick, W and S look up and down.
class OutfitRoom final : public launcher::OutfitSource {
public:
  OutfitRoom(rhi::Device& device, std::unique_ptr<online::Content> content, std::unique_ptr<online::Wardrobe> wardrobe, std::string characterId, std::string name);
  ~OutfitRoom() override;  // waits for what is still loading

  // The player's choice of button pictures, for its game's screen. They have to outlive it.
  void SetButtons(render::ButtonImages* buttons) { buttons_ = buttons; }
  void OnEvent(const platform::Event& event);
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
  const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int openList, int row) override;
  bool Changing() const override { return worn_ != shown_ && !failed_; }
  bool HasStage() const { return dressed_ && dressed_->HasStage(); }
  Own OwnScreen() const override { return failed_ || wantsStage_ == Own::None ? Own::None : dressed_ ? Own::There : Own::Coming; }
  const std::vector<Spot>& DrawOwn(render::Canvas& canvas, Vec2 screen, int openList, int row) override;
  bool OneByOne(int list) const override { return dressed_ && dressed_->OneByOne(list); }

private:
  enum class Loads { Outfit, Room };
  void Load(Loads what, std::string characterId, std::string outfit);
  void TakeLoaded();

  rhi::Device& device_;
  render::ButtonImages* buttons_ = nullptr;
  std::unique_ptr<online::Content> content_;
  std::unique_ptr<online::Wardrobe> wardrobe_;
  std::string characterId_, name_;
  std::vector<render::CanvasImage> pictures_;
  std::vector<Row> rows_;
  int listed_ = 0;
  bool listedOnce_ = false;

  std::string worn_, shown_;  // chosen, and on them
  bool failed_ = false;
  online::FigurePicture figure_;
  bool canDraw_ = false, asked_ = false;
  render::CanvasImage picture_;
  online::Character character_;
  std::unique_ptr<online::Standing> standing_;
  online::Standing::Look look_;

  // Their own game's screen: None if it has none, or it couldn't be shown.
  Own wantsStage_ = Own::None;
  std::unique_ptr<DressingStage> dressed_;
  bool stageAsked_ = false, stagePainted_ = false;

  // The loader's until `loaded_`.
  std::thread loader_;
  std::atomic<bool> loaded_{false};
  Loads loads_ = Loads::Outfit;
  std::string loadingId_, loading_, error_;
  online::Character nextCharacter_;
  std::unique_ptr<online::Standing> nextStanding_;
  std::unique_ptr<online::DressingRoom> nextRoom_;

  Rect stage_;
  bool keys_[static_cast<size_t>(platform::Key::Count)] = {};
  struct Pad {
    float x = 0.0f, y = 0.0f;
    bool closer = false, away = false;
  };
  std::map<u32, Pad> pads_;
  bool dragging_ = false;
  Vec2 mouse_;
};

}  // namespace ssx::app
