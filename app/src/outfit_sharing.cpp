#include "outfit_sharing.h"

#include "ssx/core/log.h"
#include "ssx/core/sha1.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"

#include <algorithm>
#include <charconv>
#include <format>
#include <utility>

namespace ssx::app {
namespace {

constexpr double kSettled = 2.0;    // seconds in the same outfit, before it goes to the server
constexpr size_t kMostSeen = 24;     // that can be reported
constexpr double kListAgain = 30.0;  // between questions what the server still has, in the lobby
constexpr double kTrustAgain = 30.0;  // and whether this player is trusted by now
constexpr double kSendAgain = 60.0;  // when the server had no room for it

constexpr char kSent = '~';  // before the hash, where an outfit's text has a mod's id, which can't have one

// What of an outfit's text is from mods (Content::LoadCharacter): "<own>@<type>:<board>+<outfit>", either of which may be missing,
// or for a mod of another game's "<own>@<type>=<game>/<its type>:<board>". In a game where they choose each piece of clothing (SSX 3)
// those have a '+' or '-' before each, and there is a '^' before each piece from a mod.
struct Worn {
  std::string own, boardAs, board, boardGame, outfit;  // boardAs: from the '@' to the ':'
  bool pieces = false;
  std::vector<std::string> Outfits() const {  // the ids in `outfit`
    std::vector<std::string> ids;
    for (size_t at = 0; at < outfit.size();) {
      const size_t end = pieces ? std::min(outfit.find('^', at), outfit.size()) : outfit.size();
      ids.push_back(outfit.substr(at, end - at));
      at = end + 1;
    }
    return ids;
  }
  // The clothes under the pictures (Content::LoadPainted), where they are chosen.
  std::string Clothes() const { return pieces ? own.substr(0, own.find_first_of("~@")) : std::string(); }
  bool Any() const { return !board.empty() || !outfit.empty(); }
};
Worn Split(const std::string& text) {
  Worn w{.own = text, .boardAs = {}, .board = {}, .boardGame = {}, .outfit = {}};
  w.pieces = text.empty() || text[0] < '0' || text[0] > '9';  // the others begin with a number
  const size_t plus = text.find(w.pieces ? '^' : '+');
  if (plus != std::string::npos) w.own = text.substr(0, plus), w.outfit = text.substr(plus + 1);
  if (const size_t at = w.own.find('@'); at != std::string::npos) {
    size_t colon = w.own.find_first_of(":=/", at);
    std::string game;
    if (colon != std::string::npos && w.own[colon] == '=') {
      const size_t slash = w.own.find('/', colon);
      if (slash != std::string::npos) game = w.own.substr(colon + 1, slash - colon - 1), colon = w.own.find_first_of(":/", slash + 1);
    }
    if (colon != std::string::npos && w.own[colon] == ':') w.boardAs = w.own.substr(at, colon - at + 1), w.board = w.own.substr(colon + 1), w.boardGame = std::move(game), w.own.resize(at);
  }
  return w;
}

// The pictures of the boards of a game come after those of a character, under these names: which type's.
constexpr std::string_view kBoardOf = "Board of type ";
int BoardTypeOf(std::string_view picture) {
  int type = -1;
  if (picture.starts_with(kBoardOf)) std::from_chars(picture.data() + kBoardOf.size(), picture.data() + picture.size(), type);
  return type;
}

// Whose pictures those are that are sent: a character's, in which clothes, and if their board is a mod's of another game, that game's.
std::string WhatOf(const std::string& characterId, const std::string& clothes, const std::string& boardGame) {
  std::string what = characterId;
  if (!clothes.empty()) {
    Sha1 sha;
    sha.Update(clothes.data(), clothes.size());
    what += "#" + Sha1::ToHex(sha.Finish()).substr(0, 12);
  }
  return boardGame.empty() ? what : what + "+" + boardGame;
}

// As in the names of a game's files (ModOutfit::character).
std::string KeyOf(const std::string& characterId) { return characterId.substr(characterId.rfind('/') + 1); }

const online::ModOutfit* Find(const std::vector<online::ModOutfit>& outfits, const std::string& characterId, const std::string& id) {
  const auto at = std::find_if(outfits.begin(), outfits.end(), [&](const online::ModOutfit& o) { return o.id == id && o.character == KeyOf(characterId); });
  return at == outfits.end() ? nullptr : &*at;
}

const online::ModBoard* Find(const std::vector<online::ModBoard>& boards, const std::string& id) {
  const auto at = std::find_if(boards.begin(), boards.end(), [&](const online::ModBoard& b) { return b.id == id; });
  return at == boards.end() ? nullptr : &*at;
}

}  // namespace

OutfitSharing::~OutfitSharing() {
  if (thread_.joinable()) thread_.join();
}

bool OutfitSharing::Wanted(const online::Party& party) {
  const std::vector<online::PartyMember>& all = party.Members();
  return std::count_if(all.begin(), all.end(), [](const online::PartyMember& m) { return !m.computer; }) > 1 &&
         std::any_of(all.begin(), all.end(), [](const online::PartyMember& m) { return !m.computer && Split(m.outfit).Any(); });
}

void OutfitSharing::Work(Job& job) {
  if (!job.textures) {
    online::Character character;
    std::vector<online::OutfitTexture> textures;
    std::string why = "its game isn't installed";
    if (!job.content || (job.content->CanPaint() && !job.content->LoadPainted(job.characterId, job.clothes, {}, character, textures, &why))) return log::Warn("SSX Online: the pictures of {} can't be read: {}", job.characterId, why);
    const online::Content* const boards = job.boardGame.empty() ? job.content.get() : job.boardContent.get();
    if (!boards) log::Warn("SSX Online: a board of {} can't be sent or shown: that game isn't installed", job.boardGame);
    const std::vector<online::BoardType> types = boards ? boards->BoardTypes() : std::vector<online::BoardType>{};
    for (size_t i = 0; i < types.size(); ++i) {
      online::Figure board;
      std::vector<online::OutfitTexture> its;
      if (!boards->LoadBoard(types[i].id, {}, board, its, &why) || its.empty()) return log::Warn("SSX Online: the pictures of {} can't be read: {}", types[i].id, why);
      its[0].name = std::format("{}{}", kBoardOf, i);
      textures.push_back(std::move(its[0]));
    }
    job.textures = std::make_shared<const std::vector<online::OutfitTexture>>(std::move(textures));
  }
  std::map<std::string, Image> images;
  if (!job.hash.empty()) {
    std::string hash;
    if (online::UnpackOutfit(job.packed, *job.textures, images, job.server ? online::kServerOutfits : online::kDirectOutfits, &hash) && (!job.server || hash == job.hash)) job.images = std::make_shared<std::map<std::string, Image>>(std::move(images));
    return;
  }
  if (!job.looks.empty()) {  // painted pieces: what comes of them on the clothes
    online::Character character;
    std::vector<online::OutfitTexture> worn;
    std::string why = "its game isn't installed";
    if (!job.content || !job.content->LoadPainted(job.characterId, job.clothes + job.looks, {}, character, worn, &why)) return log::Warn("SSX Online: the pictures of {} can't be read: {}", job.characterId, why);
    for (online::OutfitTexture& t : worn) {
      const auto was = std::find_if(job.textures->begin(), job.textures->end(), [&](const online::OutfitTexture& o) { return o.path == t.path; });
      if (was != job.textures->end() && was->picture.rgba != t.picture.rgba) images.emplace(t.Key(), std::move(t.picture));
    }
  }
  for (const auto& [name, path] : job.files) {
    std::vector<u8> bytes;
    if (Image picture; platform::ReadFile(path, bytes) && platform::DecodePng(bytes, 4096, picture)) images.emplace(name, std::move(picture));
  }
  const online::OutfitLimits& limits = job.server ? online::kServerOutfits : online::kDirectOutfits;
  job.packed = online::PackOutfit(*job.textures, images, limits);
  if (job.server) job.key = online::OutfitHash(job.packed, limits);
}

void OutfitSharing::Start(Job job) {
  if (const auto known = textures_.find(WhatOf(job.characterId, job.clothes, job.boardGame)); known != textures_.end()) job.textures = known->second;
  if (!job.textures || !job.looks.empty()) {
    job.content = makeContent_(std::string(online::ContentGame(job.characterId)));
    if (!job.boardGame.empty()) job.boardContent = makeContent_(job.boardGame);
  }
  job_ = std::move(job);
  done_ = false;
  thread_ = std::thread([this] {
    Work(job_);
    done_ = true;
  });
}

void OutfitSharing::Finish() {
  if (!thread_.joinable() || !done_) return;
  thread_.join();
  const std::string what = WhatOf(job_.characterId, job_.clothes, job_.boardGame);
  if (job_.textures) textures_[what] = job_.textures;
  if (job_.hash.empty()) {
    if (exchange_ && job_.characterId == mineCharacter_ && what == WhatOf(mineCharacter_, Split(mineOutfit_).Clothes(), Split(mineOutfit_).boardGame)) {
      log::Info("SSX Online: this player's outfit and board are {} bytes for the others", job_.packed.size());
      if (!job_.server) exchange_->SetMine(what, std::move(job_.packed));
      else if (send_ && !job_.packed.empty()) sending_ = what, sendingHash_ = job_.key, there_ = true, refusedWhat_ = what, refusedPacked_ = job_.packed, refusedAgain_ = -1.0, send_(what, std::move(job_.packed));
    }
  } else if (job_.images) {
    sent_[job_.key] = {job_.characterId, job_.boardGame, job_.hash, std::move(job_.images)};
    ++revision_;
  } else {
    log::Warn("SSX Online: an outfit that was sent for {} can't be used", job_.characterId);
    if (const online::OutfitExchange::Outfit* theirs = exchange_ ? exchange_->Of(job_.who) : nullptr; theirs && theirs->hash == job_.hash) exchange_->Refuse(job_.who);
  }
  job_ = {};
}

void OutfitSharing::Update(online::Party* party, bool on, double now, const Server* server) {
  if (server) send_ = server->send;
  else send_ = nullptr;
  Finish();
  if (!party || party->GetStage() == online::Party::Stage::Closed) {
    if (!sent_.empty()) ++revision_;
    exchange_.reset(), sent_.clear(), textures_.clear(), has_.clear();
    mineCharacter_.clear(), mineOutfit_.clear();
    sending_.clear(), wornSeen_.clear(), getting_.reset(), sendAgain_ = -1.0, there_ = notTrusted_ = open_ = false;
    listAgain_ = 0.0, listing_.clear(), listingMine_.clear(), seen_.clear(), refused_ = raced_ = false;
    refusedWhat_.clear(), refusedPacked_.clear();
    return;
  }
  if (!exchange_) exchange_ = std::make_unique<online::OutfitExchange>();
  exchange_->Update(*party, on, now, server ? std::optional(server->slot) : std::nullopt);
  if (server) {
    if (const std::optional<std::string> why = server->sent(); why && !sending_.empty()) {
      if (why->empty()) exchange_->SetMineThere(sending_, sendingHash_);
      else if (*why == "busy" || *why == "too_many" || *why == "no_server") sendAgain_ = now + kSendAgain;
      const bool still = *why == "not_trusted" && std::exchange(refused_, true);
      if (*why == "not_trusted") notTrusted_ = !still, refusedAgain_ = now + kTrustAgain;  // said once
      else refusedWhat_.clear(), refusedPacked_.clear();
      if (!why->empty()) there_ = false;
      if (!why->empty() && !still) log::Info("SSX Online: the server didn't take this player's outfit: {}", *why);
      sending_.clear();
    }
    if (std::optional<std::vector<u8>> got = server->got(); got && getting_) exchange_->Came(*std::exchange(getting_, std::nullopt), std::move(*got));
    if (!getting_ && (getting_ = exchange_->Next())) server->get(getting_->slot);
    if (const auto has = server->listed(); has) {
      const auto there = [&](u8 slot, const std::string& hash) { return std::find(has->begin(), has->end(), std::pair(slot, hash)) != has->end(); };
      for (const online::OutfitExchange::ToGet& o : listing_) {
        if (!there(o.slot, o.hash)) exchange_->Gone(o);
      }
      // Sending it again says whether it may be shown.
      if (!listingMine_.empty() && there_ && sending_.empty() && listingMine_ == sendingHash_ && !there(server->slot, listingMine_)) there_ = false, mineCharacter_.clear(), mineOutfit_.clear();
      listing_.clear(), listingMine_.clear();
    }
    if (party->GetStage() != online::Party::Stage::Lobby) {
      raced_ = true;
    } else if (std::exchange(raced_, false)) {
      listAgain_ = now;
      if (refused_ && sending_.empty()) mineCharacter_.clear(), mineOutfit_.clear();  // it may trust them by now
    }
    if (open_ != server->open) open_ = server->open, listAgain_ = now + 2.0;  // once the server has been told
    if (on && now >= listAgain_ && party->GetStage() == online::Party::Stage::Lobby) {
      listAgain_ = now + kListAgain;
      listing_ = exchange_->Got();
      listingMine_ = there_ && sending_.empty() ? sendingHash_ : std::string();
      if (!listing_.empty() || !listingMine_.empty()) server->list();
    }
    const online::PartyMember* const me = party->Find(party->Me());
    if (on && !refusedWhat_.empty() && refusedAgain_ >= 0.0 && now >= refusedAgain_ && sending_.empty() && exchange_->Anybody() && party->GetStage() == online::Party::Stage::Lobby &&
        me && me->characterId == mineCharacter_ && me->outfit == mineOutfit_) {
      refusedAgain_ = -1.0;
      sending_ = refusedWhat_, there_ = true, send_(sending_, refusedPacked_);
    }
    if (sendAgain_ >= 0.0 && now >= sendAgain_) sendAgain_ = -1.0, mineCharacter_.clear(), mineOutfit_.clear();
  } else {
    sending_.clear(), getting_.reset();
  }

  // This player's own, once it is another. It is read only if somebody is to have it.
  // Nor does the server get each one that they only try on.
  bool ready = true;
  if (const online::PartyMember* me = party->Find(party->Me()); server && me) {
    if (const std::string worn = me->characterId + " " + me->outfit; worn != wornSeen_) wornSeen_ = worn, wornSince_ = now;
    ready = exchange_->Anybody() && now - wornSince_ >= kSettled && sending_.empty() && party->GetStage() == online::Party::Stage::Lobby;
  }
  if (const online::PartyMember* me = party->Find(party->Me()); on && ready && me && !thread_.joinable() && (me->characterId != mineCharacter_ || me->outfit != mineOutfit_)) {
    mineCharacter_ = me->characterId, mineOutfit_ = me->outfit;
    exchange_->SetMine({}, {});
    if (server && std::exchange(there_, false)) server->send({}, {});
    sendAgain_ = -1.0;
    refusedWhat_.clear(), refusedPacked_.clear();
    if (const Worn mine = Split(mineOutfit_); mine.Any()) {
      const std::string game(online::ContentGame(mineCharacter_));
      std::map<std::string, std::string> files;
      const std::vector<online::ModOutfit> outfits = own_(game);
      std::string looks;
      for (const std::string& id : mine.Outfits()) {
        const online::ModOutfit* const outfit = Find(outfits, mineCharacter_, id);
        if (outfit && mine.pieces) looks += "^" + id;
        else if (outfit) files = outfit->pictures;
      }
      const std::vector<online::ModBoard> boards = ownBoards_(mine.boardGame.empty() ? game : mine.boardGame);
      if (const online::ModBoard* board = Find(boards, mine.board)) files.emplace(std::format("{}{}", kBoardOf, board->type), board->picture);
      if (!files.empty() || !looks.empty()) Start({.characterId = mineCharacter_, .clothes = mine.Clothes(), .looks = std::move(looks), .boardGame = mine.boardGame, .content = {}, .boardContent = {}, .textures = {}, .files = std::move(files), .hash = {}, .key = {}, .server = server != nullptr, .packed = {}, .images = {}});
    }
  }
  if (!on) {
    mineCharacter_.clear(), mineOutfit_.clear();
    refusedWhat_.clear(), refusedPacked_.clear();
    exchange_->SetMine({}, {});
    if (server && std::exchange(there_, false)) server->send({}, {});
  }

  std::set<std::string> worn;
  for (const online::PartyMember& m : std::vector<online::PartyMember>(party->Members())) {
    if (m.computer || m.id == party->Me()) continue;
    const Worn wears = Split(m.outfit);
    std::string shown = m.outfit;
    if (const online::OutfitExchange::Outfit* theirs = exchange_->Of(m.id); theirs && wears.Any() && theirs->characterId == WhatOf(m.characterId, wears.Clothes(), wears.boardGame)) {
      // Who has the mod sees it from there, as without any of this.
      const std::string game(online::ContentGame(m.characterId));
      const auto lacks = [&](const std::string& what, const auto& find) {
        const std::string key = m.characterId + " " + what;
        if (!has_.contains(key)) has_[key] = find();
        return !has_[key];
      };
      const bool outfit = !wears.outfit.empty() && lacks("+" + wears.outfit, [&] {
        const std::vector<online::ModOutfit> mods = own_(game);
        const std::vector<std::string> ids = wears.Outfits();
        return std::all_of(ids.begin(), ids.end(), [&](const std::string& id) { return Find(mods, m.characterId, id) != nullptr; });
      });
      const bool board = !wears.board.empty() && lacks("@" + wears.boardGame + ":" + wears.board, [&] { return Find(ownBoards_(wears.boardGame.empty() ? game : wears.boardGame), wears.board) != nullptr; });
      if (outfit || board) {
        const std::string key = theirs->characterId + " " + theirs->hash;
        worn.insert(key);
        const auto got = sent_.find(key);
        if (got == sent_.end()) {
          if (!thread_.joinable()) Start({.characterId = m.characterId, .clothes = wears.Clothes(), .looks = {}, .boardGame = wears.boardGame, .content = {}, .boardContent = {}, .textures = {}, .files = {}, .hash = theirs->hash, .key = key, .who = m.id, .server = server != nullptr, .packed = theirs->packed, .images = {}});
        } else {
          if (server && std::none_of(seen_.begin(), seen_.end(), [&](const Seen& s) { return s.name == m.name && s.what == theirs->characterId && s.hash == theirs->hash; })) {
            seen_.insert(seen_.begin(), {.number = ++seenEver_, .name = m.name, .characterId = m.characterId, .what = theirs->characterId, .hash = theirs->hash, .packed = theirs->packed});
            if (seen_.size() > kMostSeen) seen_.pop_back();
          }
          const auto sent = [&](bool ofBoard) { return std::any_of(got->second.images->begin(), got->second.images->end(), [&](const auto& i) { return (BoardTypeOf(i.first) >= 0) == ofBoard; }); };
          const std::string id = kSent + theirs->hash;
          shown = wears.own;
          if (!wears.board.empty()) shown += wears.boardAs + (board && sent(true) ? id : wears.board);
          if (!wears.outfit.empty()) shown += (wears.pieces ? "^" : "+") + (outfit && sent(false) ? id : wears.outfit);
        }
      }
    }
    if (shown != m.shown) party->Show(m.id, shown);
  }
  // Those that nobody wears any more. What is shown just now keeps its own.
  if (std::erase_if(sent_, [&](const auto& s) { return !worn.contains(s.first); }) > 0) ++revision_;
}

OutfitSharing::Seen OutfitSharing::Report(int number) {
  const auto at = std::find_if(seen_.begin(), seen_.end(), [&](const Seen& s) { return s.number == number; });
  if (at == seen_.end()) return {};
  Seen seen = std::move(*at);
  seen_.erase(at);
  for (const online::OutfitExchange::ToGet& o : exchange_ ? exchange_->Got() : std::vector<online::OutfitExchange::ToGet>{}) {
    if (o.hash == seen.hash) exchange_->Gone(o);
  }
  return seen;
}

std::vector<online::ModOutfit> OutfitSharing::Of(const std::string& gameId) const {
  std::vector<online::ModOutfit> out;
  for (const auto& [key, s] : sent_) {
    if (online::ContentGame(s.characterId) == gameId) out.push_back({.id = kSent + s.hash, .character = KeyOf(s.characterId), .name = {}, .pictures = {}, .images = s.images});
  }
  return out;
}

std::vector<online::ModBoard> OutfitSharing::Boards(const std::string& gameId) const {
  std::vector<online::ModBoard> out;
  for (const auto& [key, s] : sent_) {
    if ((s.boardGame.empty() ? online::ContentGame(s.characterId) : std::string_view(s.boardGame)) != gameId) continue;
    for (const auto& [name, image] : *s.images) {
      if (const int type = BoardTypeOf(name); type >= 0) out.push_back({.id = kSent + s.hash, .name = {}, .type = type, .picture = {}, .image = std::shared_ptr<const Image>(s.images, &image)});
    }
  }
  return out;
}

}  // namespace ssx::app
