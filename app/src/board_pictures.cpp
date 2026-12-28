#include "board_pictures.h"

#include "ssx/core/log.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ssx::app {

BoardPictures::~BoardPictures() {
  if (loader_.joinable()) loader_.join();
}

void BoardPictures::Update(const std::string& gameId, const ContentOf& contentOf) {
  if (loader_.joinable()) {
    if (!loaded_) return;
    loader_.join();
    constexpr Vec2 kSize(480.0f, 300.0f);
    constexpr float kHalfView = 0.25f, kAway = 1.0f / 0.8f;  // of its length, for all of it to be in the picture
    for (Loaded& l : next_) {
      auto figure = std::make_unique<online::FigurePicture>(device_);
      if (!figure->Init() || !figure->SetFigure(l.board)) continue;
      figure->Resize(kSize, Rect(0, 0, kSize.x, kSize.y));
      online::Standing::State state = l.standing->Now();
      float length = 0.0f;
      for (const online::FigureVertex& v : l.board.vertices) length = std::max(length, std::abs(v.position.x) * 2.0f);
      state.camera = {.position = {0.0f, -length * kAway * kSize.y / kSize.x * 0.5f / kHalfView, 0.0f}, .yaw = 1.5707963f, .fieldOfView = 2.0f * std::atan(kHalfView), .roll = 1.5707963f};
      pictures_[l.id] = {figure->Width(), figure->Height(), {{figure->Colour(), figure->Width(), figure->Height()}}};
      toDraw_.emplace_back(figure.get(), std::move(state));
      drawn_.push_back(std::move(figure));
    }
    next_.clear();
  }
  if (gameId.empty() || std::find(games_.begin(), games_.end(), gameId) != games_.end()) return;
  std::unique_ptr<online::Content> content = contentOf(gameId);
  if (!content) return;  // it is being installed
  games_.push_back(gameId);
  if (content->BoardTypes().empty()) return;
  loaded_ = false;
  loader_ = std::thread([this, content = std::move(content)] {
    for (const online::BoardType& type : content->BoardTypes()) {
      Loaded l{.id = type.id};
      std::vector<online::OutfitTexture> textures;
      if (std::string why; !content->LoadBoard(type.id, {}, l.board, textures, &why)) {
        log::Warn("{} has no picture: {}", type.id, why);
        continue;
      }
      l.standing = online::StandBoard(l.board, content->PaintWhite());
      next_.push_back(std::move(l));
    }
    loaded_ = true;
  });
}

void BoardPictures::Draw(rhi::CommandList& cl) {
  for (const auto& [figure, state] : toDraw_) figure->Draw(cl, state);
  toDraw_.clear();
}

}  // namespace ssx::app
