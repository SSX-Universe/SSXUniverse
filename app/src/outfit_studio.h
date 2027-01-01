#pragma once

#include "look_controls.h"
#include "ssx/core/image.h"
#include "ssx/launcher/outfit_studio.h"
#include "ssx/launcher/paint_sheet.h"
#include "ssx/online/content.h"
#include "ssx/online/figure_picture.h"
#include "ssx/platform/file.h"
#include "ssx/rhi/types.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// Where an outfit is made for somebody (the Workshop's Outfit Studio). The pictures the player has changed are PNGs in a
// folder of the character's, by the names of what they are for ("Suit.png"): whatever is there is on them, so they can be
// painted on in any program while this is open, and are still there the next time. Their colours go all the way to 255, as
// pictures do anywhere, which the game's own may not (Content::PaintWhite). Finalized, they are a mod that takes the
// place of what the character wears unless something else is chosen. A board (the Board Studio) is made in the same way,
// for a type of them instead of a character.
class OutfitStudio final : public launcher::StudioSource {
public:
  struct Setup {
    std::unique_ptr<online::Content> content;
    std::string characterId;  // or a type of board (online::BoardType)
    std::string wears;        // those to begin with (Wardrobe::Painting), or what was painted last if empty
    bool clothes = false;     // whether a piece of what they wear is painted, which is chosen first (Content::OpenClothes)
    struct Mod {
      std::string id, name, path;
      bool trueColours = false;  // launcher::WorkshopMod
    };
    std::vector<Mod> mods;    // that such a piece can go into
    std::string name, gameId, gameName, author;
    bool board = false;
    std::string folder;  // the character's, or the type's
    std::string madeIn;  // where the mod is put, to be added from there
  };
  OutfitStudio(rhi::Device& device, Setup setup);
  ~OutfitStudio() override;  // waits for what is still loading

  void OnEvent(const platform::Event& event) { controls_.OnEvent(event); }
  void Update(float dt);
  void Draw(rhi::CommandList& cl);  // outside any render pass, after the launcher's screen has said how large

  // In place of a texture: where one is being painted on, on that; otherwise a copy of it, which follows that file until this is closed. False with why not, for the player.
  bool Use(int row, const std::string& path, std::string& why);
  void Reset(int row);
  // The player's file for a texture, which is made from the game's picture if there is none. False if it can't be written.
  bool Export(int row);
  // Painting on one, which begins with what they have on. False while that isn't known.
  bool Paint(int row);
  // What is being painted on, as a new file in a folder of its own, which it gives. Empty if it can't be written.
  std::string ExportSheet();
  launcher::PaintSheet* Sheet() override { return closing_ ? nullptr : sheet_.get(); }
  int SheetRow() const override { return sheetRow_; }
  std::string SheetName() const override { return sheet_ ? textures_[static_cast<size_t>(sheetRow_)].name : std::string(); }
  const render::CanvasImage* SheetPicture() override;
  float SheetShape() const override { return shape_; }
  bool SaveSheet() override;
  void CloseSheet() override { closing_ = sheet_ != nullptr; }
  std::string Problem() const override { return error_; }
  Pen ReadPen() const override { return {controls_.Moves(), controls_.Held()}; }
  void HoldPen(bool holds) override { controls_.pen = holds; }
  const std::string& Folder() const { return folder_; }

  // Makes the mod, for which its picture is taken first: the frame that is Posing is to be captured, and handed over with
  // where in it the launcher's picture is.
  bool Changed() const override;
  void Finalize();
  void Take(const rhi::ImageData& frame, const Rect& view);  // once for its picture, and once for its icon
  bool Making() const { return maker_.joinable(); }
  struct Made {
    std::string path;  // empty if it couldn't be written
    std::string id;
    bool replaces = false;  // a mod that is there, with this in it
  };
  std::optional<Made> TakeMade();

  // What they wear and which piece of it is painted, as Content::OpenClothes has it. What was painted on others is kept, each in a folder
  // of its own, for when they are chosen again.
  const std::string& Clothes() const { return clothes_; }
  void Wear(const std::string& clothes);
  bool HasClothes() const override { return setup_.clothes; }
  bool HasPiece() const override { return !Piece().empty(); }
  const std::vector<std::string>& Mods() const override { return mods_; }
  int& Into() override { return into_; }
  const render::CanvasImage* Icon() const override { return icon_.levels.empty() || iconDue_ ? nullptr : &icon_; }
  void CaptureIcon() override { wantsIcon_ = true; }
  void RemoveIcon() override;
  const std::string& CharacterId() const { return setup_.characterId; }

  bool IsBoard() const override { return setup_.board; }
  const std::string& Name() const override { return setup_.name; }
  const std::string& GameName() const override { return setup_.gameName; }
  const std::string& GameId() const { return setup_.gameId; }
  const std::vector<Texture>& Textures() const override { return rows_; }
  std::string& OutfitName() override { return outfitName_; }
  const render::CanvasImage* Picture(Vec2 screen, const Rect& area, int row, const Rect* shownAt = nullptr) override;
  std::string Doing() const override;
  bool Posing() const override { return pose_ != Pose::None; }
  void Typing(bool typing) override { controls_.typing = typing; }

private:
  struct File {
    std::string path;                            // in `folder`
    std::optional<platform::FileStamp> stamp;    // when it was read
    std::string source;                          // what it was copied from
    std::optional<platform::FileStamp> copied;   // and when that was
  };
  // What a loader reads, all at once.
  struct Loaded {
    std::vector<online::OutfitTexture> textures;
    std::vector<File> files;
    std::vector<Image> small;   // of what is on them now, for the list
    std::vector<int> state;     // 0 the game's, 1 the player's, 2 theirs but no different, 3 one that can't be read
    online::Character character;
    online::Figure racing;      // as they race, if that is another figure than the one that stands here
    std::unique_ptr<online::Standing> standing;
    float shape = 0.0f;         // SheetShape
    float turn = 0.0f;          // for them to face the camera, the first time
    std::string error;
  };
  void Load();
  bool Read(const std::string& clothes, const std::map<std::string, Image>& paint, online::Character& out, std::vector<online::OutfitTexture>& textures, std::string* error) const;
  void TakeLoaded();
  void LookAtFiles();
  bool PutAside(const std::string& path);
  bool MakeFolder() const;
  std::string Piece() const;  // the number of the one that is painted, or empty
  void EnterFolder();
  void LeaveFolder();
  void WidenOlder();
  bool ShowFigure(bool racing);
  void Settle();  // waits for what is loading
  std::string IconPath() const;
  void ReadIcon();
  bool KeepIcon(const Image& icon);
  void StartIcon();  // draws one of the piece as they stand, on a thread
  void TakeIcon();   // waits for that, and keeps it, or goes on with the mod
  online::Standing::State PosedState() const;
  void PutSheetAway();
  std::string LayersFolder() const;  // of what is being painted on
  bool KeepLayers() const;
  void FindLayers();

  rhi::Device& device_;
  Setup setup_;
  std::string folder_;  // of the pictures: the character's, or the piece's in that
  std::string outfitName_, savedName_, clothes_;
  std::vector<std::string> mods_{"A new mod"};
  int into_ = 0;  // of those
  std::vector<online::OutfitTexture> textures_;  // with their colours up to 255
  std::vector<File> files_;
  std::vector<Texture> rows_;
  std::vector<render::CanvasImage> pictures_;

  std::unique_ptr<launcher::PaintSheet> sheet_;
  int sheetRow_ = 0;
  render::CanvasImage sheetPicture_;
  bool closing_ = false;        // the sheet goes with the next Update, once nothing draws it any more
  bool sheetSaved_ = false;     // since it was opened, so what is in the file is from here
  u32 shownRevision_ = 0;       // of the sheet, on them
  std::optional<Image> trial_;  // on them for the sheet's texture, in place of what the file has

  online::FigurePicture figure_;
  bool canDraw_ = false, asked_ = false, failed_ = false;
  bool wantsRacing_ = false, showsRacing_ = false;
  render::CanvasImage picture_;
  online::Character character_;
  online::Figure racing_;
  float shape_ = 0.0f;
  std::unique_ptr<online::Standing> standing_;
  LookControls controls_;
  std::string error_;
  float sinceLook_ = 0.0f;

  render::CanvasImage icon_;                      // of the piece in the lists of clothes, if the player gave it one
  std::optional<platform::FileStamp> iconStamp_;  // of its file, when it was read
  bool iconDue_ = true, wantsIcon_ = false;
  Image drawnIcon_;
  online::Figure painted_;   // what of them the piece is, as it was last drawn
  bool finishing_ = false;   // that is worked out for the mod, whose pictures come next
  enum class Pose { None, Picture, Icon } pose_ = Pose::None;  // what is being taken
  rhi::ImageData posed_;     // the picture, while the icon is taken

  std::thread loader_, maker_, iconMaker_;
  std::atomic<bool> loaded_{false}, made_{false}, iconDrawn_{false};
  Loaded next_;
  Made result_;
};

}  // namespace ssx::app
