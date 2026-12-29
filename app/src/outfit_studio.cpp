#include "outfit_studio.h"

#include "piece_icon.h"
#include "screenshot.h"
#include "ssx/core/json.h"
#include "ssx/core/log.h"
#include "ssx/core/packed_image.h"
#include "ssx/launcher/mod_library.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <sstream>
#include <utility>

namespace ssx::app {
namespace {

constexpr u32 kLongest = 4096;     // of a mod's pictures (docs/plans/mod-format.md)
constexpr float kLookEvery = 0.4f;  // seconds between looks at the player's files
constexpr float kShowEvery = 0.1f;  // and before what is painted shows on them
constexpr u32 kTrial = 1024;
constexpr const char* kNameFile = "name.txt";
constexpr const char* kClothesFile = "clothes.txt";
constexpr const char* kLayersFile = "layers.txt";  // a line for each, from the lowest: its number, whether it is shown, its opacity
constexpr const char* kIconFile = "Icon.png";
constexpr const char* kRangeFile = "colours.txt";  // says that the pictures beside it go up to 255

std::string Trimmed(std::string s) {
  while (!s.empty() && s.back() == ' ') s.pop_back();
  s.erase(0, std::min(s.find_first_not_of(' '), s.size()));
  return s;
}

bool ReadPicture(const std::string& path, Image& out) {
  std::vector<u8> bytes;
  return platform::ReadFile(path, bytes) && platform::DecodePng(bytes, kLongest, out);
}

// The colours of a picture from the game, whose white is `white`, up to 255, and back; the way there and back changes nothing.
void Widen(Image& image, u8 white) {
  for (size_t i = 0; i < image.rgba.size(); ++i) {
    if (i % 4 != 3) image.rgba[i] = static_cast<u8>(std::min(255u, (image.rgba[i] * 255u + white / 2u) / white));
  }
}
void Narrow(Image& image, u8 white) {
  for (size_t i = 0; i < image.rgba.size(); ++i) {
    if (i % 4 != 3) image.rgba[i] = static_cast<u8>((image.rgba[i] * u32{white} + 127u) / 255u);
  }
}

// Leaves only what is a piece's own of a picture of it (online::OutfitTexture::part): the rest is another's, and gets no colour
// either but right beside it, where textures are smoothed.
void KeepPart(Image& image, const Image& part) {
  const auto own = [&](i64 x, i64 y) {
    x = std::clamp<i64>(x, 0, image.width - 1), y = std::clamp<i64>(y, 0, image.height - 1);
    return part.rgba[static_cast<size_t>(y * part.height / image.height * part.width + x * part.width / image.width) * 4 + 3] != 0;
  };
  for (i64 y = 0; y < image.height; ++y) {
    for (i64 x = 0; x < image.width; ++x) {
      if (own(x, y)) continue;
      const bool beside = own(x - 1, y) || own(x + 1, y) || own(x, y - 1) || own(x, y + 1) || own(x - 1, y - 1) || own(x + 1, y - 1) || own(x - 1, y + 1) || own(x + 1, y + 1);
      const auto at = image.rgba.begin() + static_cast<std::ptrdiff_t>((y * image.width + x) * 4);
      std::fill(at + (beside ? 3 : 0), at + 4, u8{0});
    }
  }
}

// `part` of a captured frame at another size, each pixel the middle of what it covers.
rhi::ImageData Shrunk(const rhi::ImageData& from, const Rect& part, u32 width, u32 height) {
  rhi::ImageData out;
  out.width = width, out.height = height;
  out.rgba.resize(size_t{width} * height * 4, 255);
  const auto at = [](float start, float size, u32 i, u32 of, u32 most) { return static_cast<u32>(std::clamp(start + size * static_cast<float>(i) / static_cast<float>(of), 0.0f, static_cast<float>(most - 1))); };
  for (u32 y = 0; y < height; ++y) {
    const u32 top = at(part.y, part.h, y, height, from.height), bottom = std::max(top + 1, at(part.y, part.h, y + 1, height, from.height));
    for (u32 x = 0; x < width; ++x) {
      const u32 left = at(part.x, part.w, x, width, from.width), right = std::max(left + 1, at(part.x, part.w, x + 1, width, from.width));
      u32 sum[3] = {};
      for (u32 v = top; v < bottom; ++v) {
        for (u32 u = left; u < right; ++u) {
          for (size_t c = 0; c < 3; ++c) sum[c] += from.rgba[(size_t{v} * from.width + u) * 4 + c];
        }
      }
      for (size_t c = 0; c < 3; ++c) out.rgba[(size_t{y} * width + x) * 4 + c] = static_cast<u8>(sum[c] / ((bottom - top) * (right - left)));
    }
  }
  return out;
}

// How far to turn somebody for them to look at the camera, on the whole: their games have them stand partly aside, many with
// their head turned another way than their body, so it goes by the head. It passes some of their time, for what they do first.
float TurnToFace(online::Standing& standing, const online::Character& who) {
  constexpr float kStep = 0.1f;
  constexpr int kSteps = 80, kFirst = 40;
  online::Vec3 facing;
  for (int i = 0; i < kSteps; ++i) {
    standing.Step({}, kStep);
    if (i < kFirst) continue;
    const online::Standing::State& now = standing.Now();
    for (size_t b = 0; b < who.anatomy.bones.size() && b < now.bones.size() && b < who.figure.intoBones.size(); ++b) {
      if (who.anatomy.bones[b].part != online::BodyPart::Head) continue;
      facing = facing + now.bones[b].Direction(who.figure.intoBones[b].Direction({0.0f, -1.0f, 0.0f}));  // online::BodyPart says which way they are modelled
    }
  }
  const online::Vec3 camera = standing.Now().camera.position;
  if (facing.x * facing.x + facing.y * facing.y < 1e-6f) return 0.0f;
  return std::remainder(std::atan2(camera.y, camera.x) - std::atan2(facing.y, facing.x), 6.2831853f);
}

// Somebody as they are looked at in the studio, by a camera straight ahead of them: a menu's has them to one side of its picture.
online::Standing::State SeenAhead(online::Standing::State state) {
  const online::Vec3 to = state.head - state.camera.position;
  if (to.x * to.x + to.y * to.y > 1e-6f) state.camera.yaw = std::atan2(to.y, to.x);
  return state;
}

// How much wider than high a board's picture is as it lies on it: how far apart on the board are places of the picture that are
// as far from each other across it, and down it.
float ShapeOnBoard(const online::Figure& board) {
  std::map<i32, std::pair<float, float>> lengths;  // by texture, of the whole of it, for as much of it as is used
  std::map<i32, float> used;
  for (const online::FigurePart& part : board.parts) {
    for (u32 i = 0; i + 2 < part.indexCount; i += 3) {
      const online::FigureVertex& a = board.vertices[board.indices[part.firstIndex + i]];
      const online::FigureVertex& b = board.vertices[board.indices[part.firstIndex + i + 1]];
      const online::FigureVertex& c = board.vertices[board.indices[part.firstIndex + i + 2]];
      const Vec2 p(b.uv.x - a.uv.x, b.uv.y - a.uv.y), q(c.uv.x - a.uv.x, c.uv.y - a.uv.y);
      const float area = p.x * q.y - p.y * q.x;
      if (std::abs(area) < 1e-7f) continue;
      const online::Vec3 e = b.position - a.position, g = c.position - a.position;
      auto& [across, down] = lengths[part.texture];
      across += online::Length(e * q.y - g * p.y), down += online::Length(g * p.x - e * q.x);  // each times the area, which is the triangle's share
      used[part.texture] += std::abs(area);
    }
  }
  const auto most = std::max_element(used.begin(), used.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
  if (most == used.end()) return 0.0f;
  const auto& [across, down] = lengths[most->first];
  return across > 0.0f && down > 0.0f ? std::clamp(across / down, 0.1f, 10.0f) : 0.0f;
}

}  // namespace

OutfitStudio::OutfitStudio(rhi::Device& device, Setup setup) : device_(device), setup_(std::move(setup)), figure_(device) {
  canDraw_ = figure_.Init();
  if (!canDraw_) log::Error("The outfits' characters can't be drawn");
  for (const Setup::Mod& m : setup_.mods) mods_.push_back(m.name);
  if (std::vector<u8> worn; setup_.clothes && platform::ReadFile(platform::JoinPath(setup_.folder, kClothesFile), worn)) {
    clothes_.assign(worn.begin(), worn.end());
    if (!online::ValidOutfit(clothes_) || Piece().empty()) clothes_.clear();
  }
  EnterFolder();
  Load();
}

std::string OutfitStudio::Piece() const {
  const size_t mark = setup_.clothes ? clothes_.find(online::kPaintedMark) : std::string::npos;
  const std::string piece = mark == std::string::npos ? std::string() : clothes_.substr(mark + 1);
  return piece.find_first_not_of("0123456789") == std::string::npos ? piece : std::string();
}

void OutfitStudio::EnterFolder() {
  const std::string piece = Piece();
  folder_ = piece.empty() ? setup_.folder : platform::JoinPath(setup_.folder, piece);
  outfitName_.clear();
  if (std::vector<u8> name; platform::ReadFile(platform::JoinPath(folder_, kNameFile), name)) {
    for (const u8 c : name) {
      if (c >= 0x20 && outfitName_.size() < launcher::OutfitStudioScreen::kNameMaxChars) outfitName_ += static_cast<char>(c);
    }
  }
  savedName_ = outfitName_;
  iconDue_ = true, wantsIcon_ = false;
  WidenOlder();
}

void OutfitStudio::LeaveFolder() {
  if (outfitName_ != savedName_ && MakeFolder()) platform::WriteFile(platform::JoinPath(folder_, kNameFile), outfitName_);
}

OutfitStudio::~OutfitStudio() {
  if (loader_.joinable()) loader_.join();
  if (maker_.joinable()) maker_.join();
  if (iconMaker_.joinable()) TakeIcon();
  for (render::CanvasImage& image : pictures_) render::DestroyCanvasImage(device_, image);
  render::DestroyCanvasImage(device_, icon_);
  render::DestroyCanvasImage(device_, sheetPicture_);
  LeaveFolder();
}

void OutfitStudio::Wear(const std::string& clothes) {
  if (clothes == clothes_) return;
  Settle();
  finishing_ = false;
  TakeIcon();  // of the piece until now
  LeaveFolder();
  clothes_ = clothes;
  EnterFolder();
  if (!platform::CreateDirectories(setup_.folder) || !platform::WriteFile(platform::JoinPath(setup_.folder, kClothesFile), clothes_)) log::Warn("The clothes of {} couldn't be kept", setup_.name);
  files_.clear();  // those of another
  Load();
}

bool OutfitStudio::Read(const std::string& clothes, const std::map<std::string, Image>& paint, online::Character& out, std::vector<online::OutfitTexture>& textures, std::string* error) const {
  if (!setup_.board) return setup_.content->LoadPainted(setup_.characterId, clothes, paint, out, textures, error);
  out = {};
  return setup_.content->LoadBoard(setup_.characterId, paint, out.figure, textures, error);
}

void OutfitStudio::Load() {
  loaded_ = false;
  next_ = {};
  next_.files = files_;
  loader_ = std::thread([this, clothes = clothes_, trial = trial_, trialRow = static_cast<size_t>(sheetRow_)]() mutable {
    Loaded& n = next_;
    // What there is to paint is known once they were read as the game has them.
    if (!Read(clothes, {}, n.character, n.textures, &n.error)) return void(loaded_ = true);
    if (Piece().empty() && setup_.clothes) n.textures.clear();  // nothing is chosen yet
    const u8 white = setup_.content->PaintWhite();
    std::map<std::string, Image> paint;
    n.files.resize(n.textures.size());
    for (size_t i = 0; i < n.textures.size(); ++i) {
      File& file = n.files[i];
      Widen(n.textures[i].picture, white);
      file.path = platform::JoinPath(folder_, n.textures[i].Key() + ".png");
      file.stamp = platform::StampOf(file.path);
      Image image;
      int state = 0;
      if (file.stamp) state = !ReadPicture(file.path, image) ? 3 : image.width == n.textures[i].picture.width && image.rgba == n.textures[i].picture.rgba ? 2 : 1;
      n.state.push_back(state);
      Image& small = n.small.emplace_back(state == 1 ? image : n.textures[i].picture);
      while (std::min(small.width, small.height) > 128) HalveImage(small);
      if (trial && i == trialRow) paint.emplace(n.textures[i].path, std::move(*trial));
      else if (state == 1) paint.emplace(n.textures[i].path, std::move(image));
    }
    for (auto& [path, image] : paint) Narrow(image, white);
    if (std::vector<online::OutfitTexture> same; !paint.empty() && !Read(clothes, paint, n.character, same, &n.error)) return void(loaded_ = true);
    if (setup_.board) {
      n.shape = ShapeOnBoard(n.character.figure);
      n.standing = online::StandBoard(n.character.figure, white);
      return void(loaded_ = true);
    }
    online::Figure racing = n.character.figure;
    n.standing = online::StandUp(*setup_.content, n.character, &n.error);
    if (n.standing && n.standing->Finer()) n.racing = std::move(racing);
    if (n.standing && !standing_) n.turn = TurnToFace(*n.standing, n.character);
    // Boards aren't part of an outfit, so theirs isn't shown.
    for (online::Figure* figure : {&n.character.figure, &n.racing}) std::erase_if(figure->parts, [](const online::FigurePart& part) { return part.underfoot; });
    loaded_ = true;
  });
}

bool OutfitStudio::MakeFolder() const {
  if (!platform::CreateDirectories(folder_)) return false;
  const std::string range = platform::JoinPath(folder_, kRangeFile);
  return platform::PathExists(range) || platform::WriteFile(range, "The colours of the pictures here go from 0 to 255.\n");
}

// Pictures were kept in the game's own range at first. One that has more than that in it never was in it.
void OutfitStudio::WidenOlder() {
  if (!platform::PathExists(folder_) || platform::PathExists(platform::JoinPath(folder_, kRangeFile))) return;
  const u8 white = setup_.content->PaintWhite();
  for (const std::string& folder : {folder_, platform::JoinPath(folder_, "Exported")}) {
    for (const platform::DirectoryEntry& entry : platform::ListDirectory(folder)) {
      const std::string path = platform::JoinPath(folder, entry.name);
      Image image;
      if (!entry.name.ends_with(".png") || !ReadPicture(path, image)) continue;
      bool within = true;
      for (size_t i = 0; i < image.rgba.size(); ++i) within = within && (i % 4 == 3 || image.rgba[i] <= white);
      if (!within) continue;
      Widen(image, white);
      if (!WritePng(path, {image.width, image.height, image.rgba})) log::Warn("{} can't be written", path);
    }
  }
  MakeFolder();
}

bool OutfitStudio::ShowFigure(bool racing) {
  showsRacing_ = racing && !racing_.vertices.empty();
  return figure_.SetFigure(showsRacing_ ? racing_ : character_.figure, standing_->Pictures());
}

void OutfitStudio::TakeLoaded() {
  Loaded& n = next_;
  failed_ = (n.textures.empty() && (!setup_.clothes || HasPiece())) || !n.standing || !canDraw_;
  error_ = failed_ ? std::string(setup_.board ? "It" : "They") + " can't be shown: " + (n.error.empty() ? std::string("this computer can't draw it") : n.error) : std::string();
  if (failed_) log::Warn("{} can't be shown in the Outfit Studio: {}", setup_.name, n.error);
  if (!n.textures.empty()) {
    textures_ = std::move(n.textures), files_ = std::move(n.files);
    for (render::CanvasImage& image : pictures_) render::DestroyCanvasImage(device_, image);
    pictures_.clear(), rows_.clear();
    for (Image& image : n.small) pictures_.push_back(render::MakeCanvasImage(device_, std::move(image)));
    for (size_t i = 0; i < n.state.size(); ++i) {
      const Image& picture = textures_[i].picture;
      static const std::string kNotes[] = {"", "Yours", "Yours, not painted on yet", "Your file isn't a PNG up to 4096"};
      rows_.push_back({.name = textures_[i].name, .note = n.state[i] == 0 ? std::format("The game's, {} x {}", picture.width, picture.height) : kNotes[n.state[i]], .picture = &pictures_[i],
                       .changed = n.state[i] == 1, .wrong = n.state[i] == 3, .own = n.state[i] != 0});
    }
  }
  if (!failed_) {
    if (standing_) n.standing->Follow(*standing_);
    else controls_.look.turn = n.turn;
    shape_ = n.shape;
    standing_ = std::move(n.standing), character_ = std::move(n.character), racing_ = std::move(n.racing);
    if (!ShowFigure(wantsRacing_)) failed_ = true, error_ = "It can't be drawn.";
  }
  next_ = {};
}

void OutfitStudio::LookAtFiles() {
  bool changed = false;
  for (File& f : files_) {
    if (!f.source.empty()) {
      if (const auto now = platform::StampOf(f.source); now && now != f.copied) {
        f.copied = now;
        std::vector<u8> bytes;
        if (platform::ReadFile(f.source, bytes)) platform::WriteFile(f.path, {reinterpret_cast<const char*>(bytes.data()), bytes.size()});
      }
    }
    changed |= platform::StampOf(f.path) != f.stamp;
  }
  if (sheet_ && sheet_->Revision() != shownRevision_) {
    // While it is painted on, large ones are on them only as sharp as can be seen here, and only between strokes.
    const Image& now = sheet_->Picture();
    if (const bool large = std::max(now.width, now.height) > kTrial; !large || !sheet_->Stroking()) {
      trial_ = now, shownRevision_ = sheet_->Revision(), changed = true;
      while (std::max(trial_->width, trial_->height) > kTrial && std::min(trial_->width, trial_->height) > 1) HalveImage(*trial_);
    }
  }
  if (changed) Load();
  if (setup_.clothes && platform::StampOf(IconPath()) != iconStamp_) iconDue_ = true;
}

std::string OutfitStudio::IconPath() const { return platform::JoinPath(folder_, kIconFile); }

void OutfitStudio::ReadIcon() {
  iconDue_ = false;
  render::DestroyCanvasImage(device_, icon_);
  icon_ = {};
  iconStamp_ = HasPiece() ? platform::StampOf(IconPath()) : std::nullopt;
  if (Image image; iconStamp_ && ReadPicture(IconPath(), image)) icon_ = render::MakeCanvasImage(device_, AsIcon(std::move(image)));
}

bool OutfitStudio::KeepIcon(const Image& icon) {
  iconDue_ = true;
  return HasPiece() && MakeFolder() && WritePng(IconPath(), {icon.width, icon.height, icon.rgba});
}

void OutfitStudio::RemoveIcon() {
  if (!PutAside(IconPath())) log::Warn("{} can't be renamed", IconPath());
  iconDue_ = true;
}

void OutfitStudio::StartIcon() {
  wantsIcon_ = false;
  if (textures_.empty()) return;
  iconDrawn_ = false;
  // What of the figure the piece is shows where it changes when the piece is painted another colour all over.
  iconMaker_ = std::thread([this, clothes = clothes_, path = files_[0].path, changed = rows_[0].changed, texture = textures_[0], figure = character_.figure, state = SeenAhead(standing_->Now())] {
    Image mark;
    if (!changed || !ReadPicture(path, mark)) mark = texture.picture;
    for (size_t i = 0; i < mark.rgba.size(); ++i) mark.rgba[i] = i % 4 == 3 || mark.rgba[i] < 128 ? 255 : 0;
    Narrow(mark, setup_.content->PaintWhite());
    online::Character marked;
    std::vector<online::OutfitTexture> same;
    std::string error;
    painted_ = {};
    if (Read(clothes, {{texture.path, std::move(mark)}}, marked, same, &error) && online::StandUp(*setup_.content, marked, &error)) painted_ = PaintedPart(figure, marked.figure), drawnIcon_ = DrawIcon(painted_, state);
    else log::Warn("An icon can't be made: {}", error);
    iconDrawn_ = true;
  });
}

void OutfitStudio::TakeIcon() {
  if (!iconMaker_.joinable()) return;
  iconMaker_.join();
  if (std::exchange(finishing_, false)) return void(pose_ = Pose::Picture);
  const Image icon = std::exchange(drawnIcon_, {});
  if (icon.Empty() || !KeepIcon(icon)) error_ = icon.Empty() ? "There is nothing of it to make an icon from." : "The icon couldn't be saved.";
}

void OutfitStudio::Update(float dt) {
  if (loader_.joinable() && loaded_) loader_.join(), TakeLoaded();
  if (closing_) PutSheetAway();
  if (iconMaker_.joinable() && iconDrawn_) TakeIcon();
  if (iconDue_) ReadIcon();
  if ((wantsIcon_ || finishing_) && !loader_.joinable() && !iconMaker_.joinable() && !Making() && standing_ && !failed_) StartIcon();
  sinceLook_ += dt;
  if (!loader_.joinable() && !iconMaker_.joinable() && !Making() && !finishing_ && !Posing() && sinceLook_ >= (sheet_ && sheet_->Revision() != shownRevision_ ? kShowEvery : kLookEvery)) sinceLook_ = 0.0f, LookAtFiles();
  if (standing_ && !failed_ && wantsRacing_ != showsRacing_ && !racing_.vertices.empty()) ShowFigure(wantsRacing_);
  controls_.Update(dt);
  if (standing_) standing_->Step(controls_.look, dt);
}

bool OutfitStudio::PutAside(const std::string& path) {
  if (!platform::PathExists(path)) return true;
  const std::string aside = path.substr(0, path.size() - 4) + " (before).png";
  if (platform::PathExists(aside)) platform::RemovePath(aside);
  return platform::RenamePath(path, aside);
}

void OutfitStudio::Settle() {
  if (loader_.joinable()) loader_.join(), TakeLoaded();
}

bool OutfitStudio::Paint(int row) {
  if (row < 0 || static_cast<size_t>(row) >= files_.size() || failed_ || finishing_ || Posing()) return false;
  const Image& game = textures_[static_cast<size_t>(row)].picture;
  Image picture;
  if (!platform::PathExists(files_[static_cast<size_t>(row)].path) || !ReadPicture(files_[static_cast<size_t>(row)].path, picture)) picture = game;
  sheet_ = std::make_unique<launcher::PaintSheet>(std::move(picture), game);
  sheetRow_ = row, sheetSaved_ = false, shownRevision_ = 0;
  FindLayers();
  return true;
}

std::string OutfitStudio::LayersFolder() const { return platform::JoinPath(platform::JoinPath(folder_, "Layers"), textures_[static_cast<size_t>(sheetRow_)].Key()); }

// The layers of what was just saved, beside it: the picture itself has them all in one, as other programs and the mod want it.
bool OutfitStudio::KeepLayers() const {
  const std::string folder = LayersFolder();
  if (platform::PathExists(folder)) platform::RemovePath(folder);
  if (sheet_->LayerCount() < 2) return true;
  if (!platform::CreateDirectories(folder)) return false;
  std::string list;
  for (int i = 0; i < sheet_->LayerCount(); ++i) {
    const launcher::PaintSheet::Layer& layer = sheet_->LayerAt(i);
    if (!WritePng(platform::JoinPath(folder, std::format("{}.png", i)), {layer.pixels->width, layer.pixels->height, layer.pixels->rgba})) return false;
    list += std::format("{} {} {}\n", layer.number, layer.shown ? 1 : 0, layer.opacity);
  }
  return platform::WriteFile(platform::JoinPath(folder, kLayersFile), list);
}

// If the picture was changed elsewhere since, they aren't its own any more, and it is one layer (PaintSheet::Restore).
void OutfitStudio::FindLayers() {
  std::vector<u8> bytes;
  const std::string folder = LayersFolder();
  if (!platform::ReadFile(platform::JoinPath(folder, kLayersFile), bytes)) return;
  std::istringstream list(std::string(bytes.begin(), bytes.end()));
  std::vector<launcher::PaintSheet::Layer> layers;
  for (int number = 0, shown = 0, opacity = 0; list >> number >> shown >> opacity;) {
    auto pixels = std::make_shared<Image>();
    if (!ReadPicture(platform::JoinPath(folder, std::format("{}.png", layers.size())), *pixels)) return;
    layers.push_back({.pixels = std::move(pixels), .number = std::max(number, 0), .shown = shown != 0, .opacity = opacity});
  }
  sheet_->Restore(std::move(layers));
}

// The largest a side of the picture on the screen is: small ones are made larger with hard edges, so that their pixels can
// be told apart, and large ones smaller.
constexpr u32 kSheetShown = 2048;

const render::CanvasImage* OutfitStudio::SheetPicture() {
  if (!sheet_) return nullptr;
  const Image& from = sheet_->Picture();
  const u32 longer = std::max(from.width, from.height), larger = std::clamp(1024u / longer, 1u, 8u), smaller = (longer + kSheetShown - 1) / kSheetShown;
  const u32 width = from.width * larger / smaller, height = from.height * larger / smaller;
  if (width == 0 || height == 0) return nullptr;
  launcher::PaintSheet::Area area = sheet_->TakeDirty();
  if (sheetPicture_.levels.empty() || sheetPicture_.width != width || sheetPicture_.height != height) {
    render::DestroyCanvasImage(device_, sheetPicture_);
    sheetPicture_ = {width, height, {{device_.CreateTexture({.width = width, .height = height, .debugName = "painted picture"}), width, height}}};
    area = {0, 0, from.width, from.height};
  }
  if (area.Empty()) return &sheetPicture_;
  // What isn't this piece's of a texture is there to see where things are, and no brighter than for that.
  const online::OutfitTexture& texture = textures_[static_cast<size_t>(sheetRow_)];
  const Image* const part = texture.part ? &texture.picture : nullptr;
  constexpr u32 kDim = 4;
  const u32 left = area.x * larger / smaller, top = area.y * larger / smaller;
  const u32 right = std::min(width, ((area.x + area.width) * larger + smaller - 1) / smaller), bottom = std::min(height, ((area.y + area.height) * larger + smaller - 1) / smaller);
  if (left >= right || top >= bottom) return &sheetPicture_;
  std::vector<u8> pixels(size_t{right - left} * (bottom - top) * 4, 255);
  for (u32 y = top; y < bottom; ++y) {
    for (u32 x = left; x < right; ++x) {
      const bool theirs = !part || part->rgba[(size_t{y} * part->height / height * part->width + size_t{x} * part->width / width) * 4 + 3] != 0;
      u32 sum[3] = {};
      for (u32 v = 0; v < smaller; ++v) {
        for (u32 u = 0; u < smaller; ++u) {
          const u8* p = &from.rgba[(size_t{(y * smaller + v) / larger} * from.width + (x * smaller + u) / larger) * 4];
          for (size_t c = 0; c < 3; ++c) sum[c] += p[c];
        }
      }
      for (size_t c = 0; c < 3; ++c) pixels[(size_t{y - top} * (right - left) + (x - left)) * 4 + c] = static_cast<u8>(sum[c] / (smaller * smaller) / (theirs ? 1 : kDim));
    }
  }
  device_.UpdateTexture(sheetPicture_.levels.front().texture, {left, top, right - left, bottom - top}, pixels.data(), pixels.size());
  return &sheetPicture_;
}

bool OutfitStudio::SaveSheet() {
  if (!sheet_) return false;
  Settle();
  File& f = files_[static_cast<size_t>(sheetRow_)];
  const Image& picture = sheet_->Picture();
  // What was there before this is kept once; what is saved over after that is from here, and can be undone.
  if (!MakeFolder() || (!sheetSaved_ && !PutAside(f.path)) || !WritePng(f.path, {picture.width, picture.height, picture.rgba})) return false;
  f.source.clear(), f.copied.reset();
  sheetSaved_ = true;
  sheet_->Saved();
  if (!KeepLayers()) log::Warn("The layers of {} couldn't be kept", f.path);
  sinceLook_ = kLookEvery;
  return true;
}

std::string OutfitStudio::ExportSheet() {
  if (!sheet_) return {};
  const std::string folder = platform::JoinPath(folder_, "Exported");
  if (!MakeFolder() || !platform::CreateDirectories(folder)) return {};
  std::string path = platform::JoinPath(folder, SheetName() + ".png");
  for (int n = 2; platform::PathExists(path); ++n) path = platform::JoinPath(folder, std::format("{} {}.png", SheetName(), n));
  const Image& picture = sheet_->Picture();
  return WritePng(path, {picture.width, picture.height, picture.rgba}) ? folder : std::string();
}

void OutfitStudio::PutSheetAway() {
  Settle();
  closing_ = false;
  sheet_.reset();
  controls_.pen = false;
  render::DestroyCanvasImage(device_, sheetPicture_);
  sheetPicture_ = {};
  if (std::exchange(trial_, std::nullopt)) Load();  // back in what the file has
}

bool OutfitStudio::Use(int row, const std::string& path, std::string& why) {
  if (sheet_) {
    Image image;
    if (ReadPicture(path, image) && sheet_->Replace(std::move(image))) return true;
    return why = std::format("It has to be a PNG of up to {} x {} pixels.", kLongest, kLongest), false;
  }
  if (row == launcher::OutfitStudioScreen::kIconRow) {
    Image icon;
    if (!ReadPicture(path, icon) || icon.Empty()) return why = std::format("It has to be a PNG of up to {} x {} pixels.", kLongest, kLongest), false;
    return KeepIcon(AsIcon(std::move(icon))) || (why = "It couldn't be copied to " + folder_, false);
  }
  if (row < 0 || static_cast<size_t>(row) >= files_.size() || loader_.joinable()) return why = "Try again in a moment.", false;
  File& f = files_[static_cast<size_t>(row)];
  Image image;
  if (!ReadPicture(path, image)) return why = std::format("It has to be a PNG of up to {} x {} pixels.", kLongest, kLongest), false;
  if (platform::StampOf(path) == platform::StampOf(f.path) && platform::FileName(path) == platform::FileName(f.path)) return true;  // the very file it has
  std::vector<u8> bytes;
  const auto stamp = platform::StampOf(path);
  if (!platform::ReadFile(path, bytes) || !MakeFolder() || !PutAside(f.path) ||
      !platform::WriteFile(f.path, {reinterpret_cast<const char*>(bytes.data()), bytes.size()})) return why = "It couldn't be copied to " + folder_, false;
  f.source = path, f.copied = stamp;
  sinceLook_ = kLookEvery;
  return true;
}

void OutfitStudio::Reset(int row) {
  if (row < 0 || static_cast<size_t>(row) >= files_.size() || loader_.joinable()) return;
  File& f = files_[static_cast<size_t>(row)];
  f.source.clear(), f.copied.reset();
  if (!PutAside(f.path)) log::Warn("{} can't be renamed", f.path);
  sinceLook_ = kLookEvery;
}

bool OutfitStudio::Export(int row) {
  if (row < 0 || static_cast<size_t>(row) >= files_.size()) return false;
  const std::string& path = files_[static_cast<size_t>(row)].path;
  if (platform::PathExists(path)) return true;
  const Image& picture = textures_[static_cast<size_t>(row)].picture;
  sinceLook_ = kLookEvery;
  return MakeFolder() && WritePng(path, {picture.width, picture.height, picture.rgba});
}

bool OutfitStudio::Changed() const {
  return std::any_of(rows_.begin(), rows_.end(), [](const Texture& t) { return t.changed; });
}

void OutfitStudio::Finalize() {
  if (Making() || finishing_ || Posing()) return;
  TakeIcon();
  if (setup_.clothes) finishing_ = true;
  else pose_ = Pose::Picture;
}

// As they stand, with a camera of its own for each.
online::Standing::State OutfitStudio::PosedState() const {
  online::Standing::State state = setup_.board ? standing_->Now() : SeenAhead(standing_->Now());
  const online::Figure& all = showsRacing_ ? racing_ : character_.figure;
  constexpr float kWide = 16.0f / 9.0f, kLying = 1.25f, kAslant = 0.7854f;
  if (pose_ == Pose::Picture) state.camera = Framed(all, state, {.ratio = kWide, .roll = setup_.board ? kLying : 0.0f});
  else if (setup_.board) state.camera = Framed(all, state, {.fills = 0.95f, .roll = kAslant});
  else if (painted_.indices.empty() || showsRacing_) state.camera = Framed(all, state, {.fills = 0.92f, .top = 0.5f});
  else state.camera = Framed(painted_, state, {.fills = 0.82f, .least = 0.4f});
  return state;
}

void OutfitStudio::Take(const rhi::ImageData& frame, const Rect& view) {
  if (std::exchange(pose_, pose_ == Pose::Picture ? Pose::Icon : Pose::None) == Pose::Picture) return void(posed_ = frame);
  launcher::NewMod mod;
  mod.gameId = setup_.gameId, mod.name = Trimmed(outfitName_), mod.author = setup_.author, mod.type = setup_.board ? "board" : "outfit";
  mod.id = launcher::NewModId(mod.author.empty() ? mod.type : mod.author, setup_.name + (setup_.board ? " board " : " ") + mod.name);
  mod.tags = {setup_.name.substr(0, 20)};
  mod.description = setup_.board ? std::format("A {} board. Made in the Board Studio.", setup_.name) : setup_.clothes ? std::format("A piece of clothing for {} in SSX Online, listed with the game's own. Made in the Outfit Studio.", setup_.name) : std::format("An outfit for {}, on their Customize Outfit screen under Mod Outfits. Made in the Outfit Studio.", setup_.name);
  // Of its own beside the game's (docs/plans/mod-format.md).
  std::string folder;
  for (const char c : mod.name) {
    const bool plain = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-' || (c == ' ' && !folder.empty());
    if (plain) folder += c;
  }
  folder = Trimmed(folder);
  folder = (setup_.board ? "Boards/" : "Outfits/") + (folder.empty() ? std::string(setup_.board ? "Board" : setup_.clothes ? "Piece" : "Outfit") : folder) + "/";
  const std::string details = std::format("{{ \"name\": {}, \"{}\": {}{} }}\n", JsonQuoted(mod.name), setup_.board ? "type" : "character", JsonQuoted(setup_.name), setup_.clothes ? ", \"piece\": " + Piece() : "");
  mod.files.emplace_back(folder + (setup_.board ? "board.json" : "outfit.json"), std::vector<u8>(details.begin(), details.end()));
  std::vector<std::pair<std::string, std::string>> from;  // name in the mod, file
  for (size_t i = 0; i < rows_.size(); ++i) {
    if (rows_[i].changed) from.emplace_back(folder + textures_[i].Key() + ".png", files_[i].path);
  }
  const std::string icon = Icon() ? IconPath() : std::string();
  Image captured = icon.empty() ? std::exchange(drawnIcon_, {}) : Image{};
  drawnIcon_ = {};
  Rect wide = view;
  if (view.w * 9.0f > view.h * 16.0f) wide.w = view.h * 16.0f / 9.0f, wide.x += (view.w - wide.w) * 0.5f;
  else wide.h = view.w * 9.0f / 16.0f, wide.y += (view.h - wide.h) * 0.5f;
  made_ = false;
  Setup::Mod into;
  if (into_ > 0 && static_cast<size_t>(into_) <= setup_.mods.size()) into = setup_.mods[static_cast<size_t>(into_) - 1];
  const Image part = setup_.clothes && !textures_.empty() && textures_[0].part ? textures_[0].picture : Image{};
  maker_ = std::thread([this, white = setup_.content->PaintWhite(), mod = std::move(mod), from = std::move(from), into = std::move(into), part, folder, icon, captured = std::move(captured), frame, whole = std::exchange(posed_, {}), wide]() mutable {
    result_ = {{}, into.id.empty() ? mod.id : into.id, !into.id.empty()};
    if (frame.width > 0 && frame.height > 0 && whole.width == frame.width && whole.height == frame.height) {
      const Rect square(wide.x + (wide.w - wide.h) * 0.5f, wide.y, wide.h, wide.h);
      mod.picture = PngOf(Shrunk(whole, wide, 1280, 720)), mod.icon = PngOf(Shrunk(frame, square, 256, 256));
    }
    bool all = true;
    for (auto& [name, path] : from) {
      std::vector<u8> bytes;
      Image image;  // it may have changed since
      all = all && platform::ReadFile(path, bytes) && platform::DecodePng(bytes, kLongest, image);
      if (!all) break;
      Narrow(image, white);
      if (!part.Empty()) KeepPart(image, part);
      mod.files.emplace_back(name, PngOf({image.width, image.height, std::move(image.rgba)}));
    }
    if (Image listed = std::move(captured); !listed.Empty() || (!icon.empty() && ReadPicture(icon, listed))) {
      listed = AsIcon(std::move(listed));
      mod.files.emplace_back(folder + kIconFile, PngOf({listed.width, listed.height, std::move(listed.rgba)}));
    }
    const std::string path = platform::JoinPath(setup_.madeIn, result_.id + ".zip");
    if (all && platform::CreateDirectories(setup_.madeIn) && (into.id.empty() ? launcher::WriteMod(path, mod) : launcher::AddToMod(into.path, path, folder, mod.files))) result_.path = path;
    made_ = true;
  });
}

std::optional<OutfitStudio::Made> OutfitStudio::TakeMade() {
  if (!maker_.joinable() || !made_) return std::nullopt;
  maker_.join();
  return std::exchange(result_, {});
}

const render::CanvasImage* OutfitStudio::Picture(Vec2 screen, const Rect& area, int row, const Rect* shownAt) {
  if (!Posing()) controls_.stage = shownAt ? *shownAt : area;
  // What they only have on in a race is shown as they race.
  if (row >= 0 && static_cast<size_t>(row) < textures_.size()) wantsRacing_ = textures_[static_cast<size_t>(row)].onlyRacing;
  if (!canDraw_ || !standing_ || failed_) return nullptr;
  figure_.Resize(screen, area);
  asked_ = true;
  picture_ = {figure_.Width(), figure_.Height(), {{figure_.Colour(), figure_.Width(), figure_.Height()}}};
  return &picture_;
}

std::string OutfitStudio::Doing() const {
  if (Making() || finishing_ || Posing()) return std::format("Saving your {}\xE2\x80\xA6", Thing());
  if (!error_.empty()) return error_;
  if (wantsIcon_ || iconMaker_.joinable()) return "Making its icon\xE2\x80\xA6";
  return loader_.joinable() ? "Changing\xE2\x80\xA6" : "";
}

void OutfitStudio::Draw(rhi::CommandList& cl) {
  if (std::exchange(asked_, false) && standing_) figure_.Draw(cl, Posing() ? PosedState() : standing_->Now());
}

}  // namespace ssx::app
