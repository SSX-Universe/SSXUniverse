#include "outfit_sharing.h"

#include "ssx/core/log.h"
#include "ssx/platform/filesystem.h"
#include "ssx/platform/png.h"

#include <algorithm>
#include <format>
#include <utility>

namespace ssx::app {
namespace {

constexpr char kSent = '~';  // before the hash, where an outfit's text has a mod's id, which can't have one

// An outfit's text without the mod's, and that by itself.
std::pair<std::string, std::string> Split(const std::string& outfit) {
  const size_t plus = outfit.find('+');
  return plus == std::string::npos ? std::pair{outfit, std::string()} : std::pair{outfit.substr(0, plus), outfit.substr(plus + 1)};
}

// As in the names of a game's files (ModOutfit::character).
std::string KeyOf(const std::string& characterId) { return characterId.substr(characterId.rfind('/') + 1); }

const online::ModOutfit* Find(const std::vector<online::ModOutfit>& outfits, const std::string& characterId, const std::string& id) {
  const auto at = std::find_if(outfits.begin(), outfits.end(), [&](const online::ModOutfit& o) { return o.id == id && o.character == KeyOf(characterId); });
  return at == outfits.end() ? nullptr : &*at;
}

}  // namespace

OutfitSharing::~OutfitSharing() {
  if (thread_.joinable()) thread_.join();
}

bool OutfitSharing::Wanted(const online::Party& party) {
  const std::vector<online::PartyMember>& all = party.Members();
  return std::count_if(all.begin(), all.end(), [](const online::PartyMember& m) { return !m.computer; }) > 1 &&
         std::any_of(all.begin(), all.end(), [](const online::PartyMember& m) { return !m.computer && !Split(m.outfit).second.empty(); });
}

void OutfitSharing::Work(Job& job) {
  if (!job.textures) {
    online::Character character;
    std::vector<online::OutfitTexture> textures;
    std::string why = "its game isn't installed";
    if (!job.content || !job.content->LoadPainted(job.characterId, {}, character, textures, &why)) return log::Warn("SSX Online: the pictures of {} can't be read: {}", job.characterId, why);
    job.textures = std::make_shared<const std::vector<online::OutfitTexture>>(std::move(textures));
  }
  std::map<std::string, Image> images;
  if (!job.hash.empty()) {
    if (online::UnpackOutfit(job.packed, *job.textures, images)) job.images = std::make_shared<std::map<std::string, Image>>(std::move(images));
    return;
  }
  for (const auto& [name, path] : job.files) {
    std::vector<u8> bytes;
    if (Image picture; platform::ReadFile(path, bytes) && platform::DecodePng(bytes, 4096, picture)) images.emplace(name, std::move(picture));
  }
  job.packed = online::PackOutfit(*job.textures, images);
}

void OutfitSharing::Start(Job job) {
  if (const auto known = textures_.find(job.characterId); known != textures_.end()) job.textures = known->second;
  else job.content = makeContent_(std::string(online::ContentGame(job.characterId)));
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
  if (job_.textures) textures_[job_.characterId] = job_.textures;
  if (job_.hash.empty()) {
    if (exchange_ && job_.characterId == mineCharacter_) {
      log::Info("SSX Online: this player's outfit is {} bytes for the others", job_.packed.size());
      exchange_->SetMine(job_.characterId, std::move(job_.packed));
    }
  } else {
    if (!job_.images) log::Warn("SSX Online: an outfit that was sent for {} can't be used", job_.characterId);
    sent_[job_.hash] = {job_.characterId, std::move(job_.images)};
    ++revision_;
  }
  job_ = {};
}

void OutfitSharing::Update(online::Party* party, bool on, double now) {
  Finish();
  if (!party || party->GetStage() == online::Party::Stage::Closed) {
    if (!sent_.empty()) ++revision_;
    exchange_.reset(), sent_.clear(), textures_.clear(), has_.clear(), lacks_.clear();
    mineCharacter_.clear(), mineOutfit_.clear();
    return;
  }
  if (!exchange_) exchange_ = std::make_unique<online::OutfitExchange>();
  exchange_->Update(*party, on, now);

  // This player's own, once it is another. It is read only if somebody is to have it.
  if (const online::PartyMember* me = party->Find(party->Me()); on && me && !thread_.joinable() && (me->characterId != mineCharacter_ || me->outfit != mineOutfit_)) {
    mineCharacter_ = me->characterId, mineOutfit_ = me->outfit;
    exchange_->SetMine({}, {});
    if (const std::string id = Split(mineOutfit_).second; !id.empty()) {
      const std::vector<online::ModOutfit> own = own_(std::string(online::ContentGame(mineCharacter_)));
      if (const online::ModOutfit* outfit = Find(own, mineCharacter_, id)) Start({.characterId = mineCharacter_, .content = {}, .textures = {}, .files = outfit->pictures, .hash = {}, .packed = {}, .images = {}});
    }
  }
  if (!on) mineCharacter_.clear(), mineOutfit_.clear();

  std::set<std::string> worn;
  for (const online::PartyMember& m : std::vector<online::PartyMember>(party->Members())) {
    if (m.computer || m.id == party->Me()) continue;
    const auto [wear, id] = Split(m.outfit);
    std::string shown = m.outfit;
    if (const online::OutfitExchange::Outfit* theirs = exchange_->Of(m.id); theirs && !id.empty() && theirs->characterId == m.characterId) {
      // Who has the mod sees it from there, as without any of this.
      const std::string key = m.characterId + " " + m.outfit;
      if (!has_.contains(key) && !lacks_.contains(key)) (Find(own_(std::string(online::ContentGame(m.characterId))), m.characterId, id) ? has_ : lacks_).insert(key);
      if (lacks_.contains(key)) {
        worn.insert(theirs->hash);
        const auto got = sent_.find(theirs->hash);
        if (got == sent_.end()) {
          if (!thread_.joinable()) Start({.characterId = m.characterId, .content = {}, .textures = {}, .files = {}, .hash = theirs->hash, .packed = theirs->packed, .images = {}});
        } else if (!got->second.images) {
          exchange_->Refuse(m.id);
        } else if (got->second.characterId == m.characterId) {
          shown = std::format("{}+{}{}", wear, kSent, theirs->hash);
        }
      }
    }
    if (shown != m.shown) party->Show(m.id, shown);
  }
  // Those that nobody wears any more. What is shown just now keeps its own.
  if (std::erase_if(sent_, [&](const auto& s) { return !worn.contains(s.first); }) > 0) ++revision_;
}

std::vector<online::ModOutfit> OutfitSharing::Of(const std::string& gameId) const {
  std::vector<online::ModOutfit> out;
  for (const auto& [hash, s] : sent_) {
    if (s.images && online::ContentGame(s.characterId) == gameId) out.push_back({.id = kSent + hash, .character = KeyOf(s.characterId), .name = {}, .pictures = {}, .images = s.images});
  }
  return out;
}

}  // namespace ssx::app
