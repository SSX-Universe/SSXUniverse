#include "outfit_sharing.h"

#include "ssx/core/log.h"
#include "ssx/core/sha1.h"
#include "ssx/online/made_character.h"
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

// Somebody with something from mods on, as an outfit's text has it.
struct Wearer {
  online::Recipe::From who;
  Worn wears;
  bool boards = true;  // whether their board is to be seen
};
// All of those that a character is of: themself, or whom the pieces of one that was made are from. Only those with something from
// mods, in the same order on every machine.
std::vector<Wearer> WearersOf(const std::string& characterId, const std::string& outfit) {
  std::vector<Wearer> all;
  if (online::ContentGame(characterId) != online::kMadeGame) {
    all.push_back({{characterId, outfit}, Split(outfit)});
  } else if (online::Recipe recipe; online::ReadRecipe(outfit, recipe)) {
    all.push_back({recipe.base, Split(recipe.base.outfit)});
    for (size_t i = 0; i < online::kRegions; ++i) {
      const online::Recipe::From& from = recipe.Of(static_cast<online::Region>(i));
      if (std::none_of(all.begin(), all.end(), [&](const Wearer& w) { return w.who == from; })) all.push_back({from, Split(from.outfit), false});
    }
  }
  std::erase_if(all, [](const Wearer& w) { return w.wears.outfit.empty() && (w.wears.board.empty() || !w.boards); });
  return all;
}

// A picture is sent by its number, of which each wearer has this many: there are never more than six of them.
constexpr size_t kNumbers = 42;
static_assert(kNumbers * (online::kRegions + 1) <= 256);
std::string Prefix(size_t source) { return std::format("{}/", source); }

// Whose pictures those are that are sent: a character's, in which clothes, and if their board is a mod's of another game, that game's.
// Of one that was made it is the first of the wearers, with all of them in the digits, so that it is a name of the same kind: the
// server takes no other.
std::string WhatOf(const std::vector<Wearer>& wearers) {
  if (wearers.empty()) return {};
  std::string all = wearers[0].wears.Clothes();
  if (wearers.size() > 1 || !wearers[0].boards) {
    all = "made";
    for (const Wearer& w : wearers) all += " " + w.who.id + " " + w.wears.Clothes() + (w.boards ? " " : " - ") + w.wears.boardGame;
  }
  std::string what = wearers[0].who.id;
  if (!all.empty()) {
    Sha1 sha;
    sha.Update(all.data(), all.size());
    what += "#" + Sha1::ToHex(sha.Finish()).substr(0, 12);
  }
  return !wearers[0].boards || wearers[0].wears.boardGame.empty() ? what : what + "+" + wearers[0].wears.boardGame;
}
// The character in such a name.
std::string RiderOf(const std::string& what) { return what.substr(0, what.find_first_of("#+")); }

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
         std::any_of(all.begin(), all.end(), [](const online::PartyMember& m) { return !m.computer && !WearersOf(m.characterId, m.outfit).empty(); });
}

bool OutfitSharing::ReadOwn(Source& source, std::vector<online::OutfitTexture>& textures) {
  online::Character character;
  std::string why = "its game isn't installed";
  if (!source.content || (source.content->CanPaint() && !source.content->LoadPainted(source.characterId, source.clothes, {}, character, textures, &why))) return log::Warn("SSX Online: the pictures of {} can't be read: {}", source.characterId, why), false;
  const online::Content* const boards = !source.boards ? nullptr : source.boardGame.empty() ? source.content.get() : source.boardContent.get();
  if (!boards && source.boards) log::Warn("SSX Online: a board of {} can't be sent or shown: that game isn't installed", source.boardGame);
  const std::vector<online::BoardType> types = boards ? boards->BoardTypes() : std::vector<online::BoardType>{};
  for (size_t i = 0; i < types.size(); ++i) {
    online::Figure board;
    std::vector<online::OutfitTexture> its;
    if (!boards->LoadBoard(types[i].id, {}, board, its, &why) || its.empty()) return log::Warn("SSX Online: the pictures of {} can't be read: {}", types[i].id, why), false;
    its[0].name = std::format("{}{}", kBoardOf, i);
    textures.push_back(std::move(its[0]));
  }
  return true;
}

void OutfitSharing::Work(Job& job) {
  if (!job.textures) {
    std::vector<online::OutfitTexture> all;
    bool any = false;
    for (size_t i = 0; i < job.sources.size(); ++i) {
      std::vector<online::OutfitTexture> its;
      if (!ReadOwn(job.sources[i], its)) its.clear();  // of one that was made, the rest can still be shown
      any |= !its.empty();
      if (job.sources.size() > 1) {
        if (its.size() > kNumbers) log::Warn("SSX Online: {} has more pictures than can be sent", job.sources[i].characterId);
        its.resize(kNumbers);
      }
      for (online::OutfitTexture& t : its) {
        t.file = Prefix(i) + t.Key();
        all.push_back(std::move(t));
      }
    }
    if (!any) return;
    job.textures = std::make_shared<const std::vector<online::OutfitTexture>>(std::move(all));
  }
  Pictures images;
  if (!job.hash.empty()) {
    std::string hash;
    if (!online::UnpackOutfit(job.packed, *job.textures, images, job.server ? online::kServerOutfits : online::kDirectOutfits, &hash) || (job.server && hash != job.hash)) return;
    for (size_t i = 0; i < job.sources.size(); ++i) {
      Pictures its;
      for (auto& [key, picture] : images) {
        if (key.starts_with(Prefix(i))) its.emplace(key.substr(Prefix(i).size()), std::move(picture));
      }
      job.images.push_back(std::make_shared<const Pictures>(std::move(its)));
    }
    return;
  }
  for (size_t i = 0; i < job.sources.size(); ++i) {
    const Source& source = job.sources[i];
    if (!source.looks.empty()) {  // painted pieces: what comes of them on the clothes
      online::Character character;
      std::vector<online::OutfitTexture> worn;
      std::string why = "its game isn't installed";
      if (!source.content || !source.content->LoadPainted(source.characterId, source.clothes + source.looks, {}, character, worn, &why)) {
        log::Warn("SSX Online: the pictures of {} can't be read: {}", source.characterId, why);
        continue;
      }
      for (online::OutfitTexture& t : worn) {
        const std::string key = Prefix(i) + t.Key();
        const auto was = std::find_if(job.textures->begin(), job.textures->end(), [&](const online::OutfitTexture& o) { return o.path == t.path && o.Key().starts_with(Prefix(i)); });
        if (was != job.textures->end() && was->picture.rgba != t.picture.rgba) images.emplace(key, std::move(t.picture));
      }
    }
    for (const auto& [name, path] : source.files) {
      std::vector<u8> bytes;
      if (Image picture; platform::ReadFile(path, bytes) && platform::DecodePng(bytes, 4096, picture)) images.emplace(Prefix(i) + name, std::move(picture));
    }
  }
  const online::OutfitLimits& limits = job.server ? online::kServerOutfits : online::kDirectOutfits;
  job.packed = online::PackOutfit(*job.textures, images, limits);
  if (job.server) job.key = online::OutfitHash(job.packed, limits);
}

void OutfitSharing::Start(Job job) {
  if (const auto known = textures_.find(job.what); known != textures_.end()) job.textures = known->second;
  for (Source& s : job.sources) {
    if (job.textures && s.looks.empty()) continue;
    s.content = makeContent_(std::string(online::ContentGame(s.characterId)));
    if (s.boards && !s.boardGame.empty()) s.boardContent = makeContent_(s.boardGame);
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
  const std::string what = job_.what;
  if (job_.textures) textures_[what] = job_.textures;
  if (job_.hash.empty()) {
    if (exchange_ && what == WhatOf(WearersOf(mineCharacter_, mineOutfit_))) {
      log::Info("SSX Online: this player's outfit and board are {} bytes for the others", job_.packed.size());
      if (!job_.server) exchange_->SetMine(what, std::move(job_.packed));
      else if (send_ && !job_.packed.empty()) sending_ = what, sendingHash_ = job_.key, there_ = true, refusedWhat_ = what, refusedPacked_ = job_.packed, refusedAgain_ = -1.0, send_(what, std::move(job_.packed));
    }
  } else if (!job_.images.empty()) {
    Sent sent;
    for (size_t i = 0; i < job_.sources.size(); ++i) {
      // The recipe of one that was made has little room, as each wearer has one of these.
      const Source& s = job_.sources[i];
      const bool made = job_.sources.size() > 1 || !s.boards;
      sent.of.push_back({s.characterId, s.boardGame, made ? std::format("{}{}.{}", kSent, job_.hash.substr(0, 16), i) : kSent + job_.hash, job_.images[i]});
    }
    sent_[job_.key] = std::move(sent);
    ++revision_;
  } else {
    log::Warn("SSX Online: an outfit that was sent for {} can't be used", what);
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
    if (const std::vector<Wearer> mine = WearersOf(mineCharacter_, mineOutfit_); !mine.empty()) {
      Job job;
      job.what = WhatOf(mine), job.server = server != nullptr;
      bool any = false;
      for (const Wearer& w : mine) {
        const std::string game(online::ContentGame(w.who.id));
        Source source{.characterId = w.who.id, .clothes = w.wears.Clothes(), .looks = {}, .boardGame = w.wears.boardGame, .boards = w.boards, .content = {}, .boardContent = {}, .files = {}};
        const std::vector<online::ModOutfit> outfits = own_(game);
        for (const std::string& id : w.wears.Outfits()) {
          const online::ModOutfit* const outfit = Find(outfits, w.who.id, id);
          if (outfit && w.wears.pieces) source.looks += "^" + id;
          else if (outfit) source.files = outfit->pictures;
        }
        const std::vector<online::ModBoard> boards = w.boards ? ownBoards_(w.wears.boardGame.empty() ? game : w.wears.boardGame) : std::vector<online::ModBoard>{};
        if (const online::ModBoard* board = Find(boards, w.wears.board)) source.files.emplace(std::format("{}{}", kBoardOf, board->type), board->picture);
        any |= !source.files.empty() || !source.looks.empty();
        job.sources.push_back(std::move(source));
      }
      if (any) Start(std::move(job));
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
    const std::vector<Wearer> wearers = WearersOf(m.characterId, m.outfit);
    std::string shown = m.outfit;
    if (const online::OutfitExchange::Outfit* theirs = exchange_->Of(m.id); theirs && !wearers.empty() && theirs->characterId == WhatOf(wearers)) {
      // Who has the mod sees it from there, as without any of this.
      struct Lacks { bool outfit = false, board = false; };
      std::vector<Lacks> all;
      bool any = false;
      for (const Wearer& w : wearers) {
        const std::string game(online::ContentGame(w.who.id));
        const auto lacks = [&](const std::string& what, const auto& find) {
          const std::string key = w.who.id + " " + what;
          if (!has_.contains(key)) has_[key] = find();
          return !has_[key];
        };
        Lacks l;
        l.outfit = !w.wears.outfit.empty() && lacks("+" + w.wears.outfit, [&] {
          const std::vector<online::ModOutfit> mods = own_(game);
          const std::vector<std::string> ids = w.wears.Outfits();
          return std::all_of(ids.begin(), ids.end(), [&](const std::string& id) { return Find(mods, w.who.id, id) != nullptr; });
        });
        l.board = w.boards && !w.wears.board.empty() && lacks("@" + w.wears.boardGame + ":" + w.wears.board, [&] { return Find(ownBoards_(w.wears.boardGame.empty() ? game : w.wears.boardGame), w.wears.board) != nullptr; });
        any |= l.outfit || l.board;
        all.push_back(l);
      }
      if (any) {
        const std::string key = theirs->characterId + " " + theirs->hash;
        worn.insert(key);
        const auto got = sent_.find(key);
        if (got == sent_.end()) {
          if (!thread_.joinable()) {
            Job job;
            job.what = theirs->characterId, job.hash = theirs->hash, job.key = key, job.who = m.id, job.server = server != nullptr, job.packed = theirs->packed;
            for (const Wearer& w : wearers) job.sources.push_back({.characterId = w.who.id, .clothes = w.wears.Clothes(), .looks = {}, .boardGame = w.wears.boardGame, .boards = w.boards, .content = {}, .boardContent = {}, .files = {}});
            Start(std::move(job));
          }
        } else {
          if (server && std::none_of(seen_.begin(), seen_.end(), [&](const Seen& s) { return s.name == m.name && s.what == theirs->characterId && s.hash == theirs->hash; })) {
            seen_.insert(seen_.begin(), {.number = ++seenEver_, .name = m.name, .characterId = RiderOf(theirs->characterId), .what = theirs->characterId, .hash = theirs->hash, .packed = theirs->packed});
            if (seen_.size() > kMostSeen) seen_.pop_back();
          }
          online::Recipe recipe;
          const bool made = online::ContentGame(m.characterId) == online::kMadeGame && online::ReadRecipe(m.outfit, recipe);
          const online::Recipe was = recipe;
          for (size_t i = 0; i < wearers.size() && i < got->second.of.size(); ++i) {
            const Worn& wears = wearers[i].wears;
            const Sent::Of& its = got->second.of[i];
            const auto sent = [&](bool ofBoard) { return std::any_of(its.images->begin(), its.images->end(), [&](const auto& p) { return (BoardTypeOf(p.first) >= 0) == ofBoard; }); };
            std::string text = wears.own;
            if (!wears.board.empty()) text += wears.boardAs + (all[i].board && sent(true) ? its.id : wears.board);
            if (!wears.outfit.empty()) text += (wears.pieces ? "^" : "+") + (all[i].outfit && sent(false) ? its.id : wears.outfit);
            if (!made) {
              shown = text;
              continue;
            }
            if (was.base == wearers[i].who) recipe.base.outfit = text;
            for (size_t r = 0; r < online::kRegions; ++r) {
              if (was.regions[r] == wearers[i].who) recipe.regions[r].outfit = text;
            }
          }
          if (made) {
            if (std::string text = online::WriteRecipe(recipe); !text.empty()) shown = std::move(text);
          }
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
  for (const auto& [key, sent] : sent_) {
    for (const Sent::Of& s : sent.of) {
      if (online::ContentGame(s.characterId) == gameId) out.push_back({.id = s.id, .character = KeyOf(s.characterId), .name = {}, .pictures = {}, .images = s.images});
    }
  }
  return out;
}

std::vector<online::ModBoard> OutfitSharing::Boards(const std::string& gameId) const {
  std::vector<online::ModBoard> out;
  for (const auto& [key, sent] : sent_) {
    for (const Sent::Of& s : sent.of) {
      if ((s.boardGame.empty() ? online::ContentGame(s.characterId) : std::string_view(s.boardGame)) != gameId) continue;
      for (const auto& [name, image] : *s.images) {
        if (const int type = BoardTypeOf(name); type >= 0) out.push_back({.id = s.id, .name = {}, .type = type, .picture = {}, .image = std::shared_ptr<const Image>(s.images, &image)});
      }
    }
  }
  return out;
}

}  // namespace ssx::app
