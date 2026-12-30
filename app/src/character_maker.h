#pragma once

#include "look_controls.h"
#include "ssx/core/image.h"
#include "ssx/launcher/character_creator.h"
#include "ssx/online/content.h"
#include "ssx/online/figure_picture.h"
#include "ssx/online/made_character.h"

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// Where a character is put together from pieces of the games' riders (the Workshop's Character Creator). Each change loads on a
// thread of its own, with them as they were shown until then.
class CharacterMaker final : public launcher::CreatorSource {
public:
  struct Setup {
    std::unique_ptr<online::Content> content;  // online::MakeMadeContent
    std::string id;                            // of the one that is changed; empty for a new one
    std::string name;
    online::Recipe recipe;
    std::function<std::string(const std::string& characterId)> outfitOf;  // what a rider wears who is chosen for a piece
    std::function<u8(const std::string& characterId)> whiteOf;           // Content::PaintWhite of their game
  };
  CharacterMaker(rhi::Device& device, Setup setup);
  ~CharacterMaker() override;  // waits for what is still loading

  void OnEvent(const platform::Event& event) { controls_.OnEvent(event); }
  void Update(float dt);
  void Draw(rhi::CommandList& cl);  // outside any render pass, after the launcher's screen has said how large

  // What the rider of a piece wears, to be chosen on their outfit screen, and what was.
  const online::Recipe::From& Dressed(int piece) const { return piece > 0 ? recipe_.Of(static_cast<online::Region>(piece - 1)) : recipe_.base; }
  // What of that rider is seen on them: the body's own is where nobody else's is.
  online::Wardrobe::Shown ShownOf(int piece) const;
  void Wear(int piece, const std::string& outfit);
  void Refresh(std::unique_ptr<online::Content> content);  // the mods in it have changed

  // To be kept: their picture for the lists, and how they are made; empty if they can't be, which Doing says.
  std::string Finish(Image& picture);
  const std::string& Id() const { return setup_.id; }

  std::string& CharacterName() override { return name_; }
  const std::vector<Piece>& Pieces() const override { return pieces_; }
  void SetPiece(int piece, const std::string& riderId) override;
  const std::vector<Measure>& Measures() const override { return measures_; }
  void SetMeasure(int measure, int percent) override;
  bool Changed() const override { return name_ != setup_.name || !(recipe_ == setup_.recipe); }
  const render::CanvasImage* Picture(Vec2 screen, const Rect& area) override;
  std::string Doing() const override;
  void Typing(bool typing) override { controls_.typing = typing; }

private:
  struct Loaded {
    online::Recipe recipe;
    online::Character character;
    std::unique_ptr<online::Standing> standing;
    bool turns = false;  // somebody else's body, who stands another way
    float turn = 0.0f;   // for them to face the camera then
    std::string error;
  };
  void List();  // what the screen shows of the recipe
  void Load();
  void TakeLoaded();

  Setup setup_;
  std::string name_;
  online::Recipe recipe_, shown_;  // `shown_`: that was loaded last
  std::vector<Piece> pieces_;
  std::vector<Measure> measures_;
  online::FigurePicture figure_;
  bool canDraw_ = false, asked_ = false;
  render::CanvasImage picture_;
  online::Character character_;
  std::unique_ptr<online::Standing> standing_;
  std::string stands_;  // whose body that is
  LookControls controls_;
  std::string error_;
  std::thread loader_;
  std::atomic<bool> loaded_{false};
  Loaded next_;
};

}  // namespace ssx::app
