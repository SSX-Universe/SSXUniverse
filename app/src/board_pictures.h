#pragma once

#include "ssx/online/content.h"
#include "ssx/online/figure_picture.h"
#include "ssx/render/canvas.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// What each type of a game's boards looks like, for the cards of the Workshop's Board Studio: drawn once from the player's
// install, lying on their sides, the base over the top.
class BoardPictures {
public:
  explicit BoardPictures(rhi::Device& device) : device_(device) {}
  ~BoardPictures();  // waits for what is still loading
  BoardPictures(const BoardPictures&) = delete;
  BoardPictures& operator=(const BoardPictures&) = delete;

  using ContentOf = std::function<std::unique_ptr<online::Content>(const std::string& gameId)>;
  void Update(const std::string& gameId, const ContentOf& contentOf);  // of the game that is looked at
  void Draw(rhi::CommandList& cl);  // outside any render pass, before the frame that shows them
  const std::map<std::string, render::CanvasImage>& All() const { return pictures_; }  // by the types' ids

private:
  struct Loaded {
    std::string id;
    online::Figure board;
    std::unique_ptr<online::Standing> standing;
  };
  rhi::Device& device_;
  std::vector<std::string> games_;  // that were read
  std::vector<std::unique_ptr<online::FigurePicture>> drawn_;
  std::vector<std::pair<online::FigurePicture*, online::Standing::State>> toDraw_;
  std::map<std::string, render::CanvasImage> pictures_;
  std::vector<Loaded> next_;
  std::thread loader_;
  std::atomic<bool> loaded_{false};
};

}  // namespace ssx::app
