#pragma once

#include "ssx/online/outfit_share.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// Has an online party's players see the outfits and boards from mods that the others have on, where both want to (ADR 0010, which also says how
// to take this out again). Pictures are read, packed and put together on a thread of its own; what others sent stays in
// memory, until the party is over.
class OutfitSharing {
public:
  // The content of a game by its id, without what others sent; null for one that isn't installed.
  using MakeContent = std::function<std::unique_ptr<online::Content>(const std::string& gameId)>;
  // The outfits that this player's own mods have for a game's characters.
  using OwnOutfits = std::function<std::vector<online::ModOutfit>(const std::string& gameId)>;

  using OwnBoards = std::function<std::vector<online::ModBoard>(const std::string& gameId)>;

  OutfitSharing(MakeContent makeContent, OwnOutfits own, OwnBoards ownBoards) : makeContent_(std::move(makeContent)), own_(std::move(own)), ownBoards_(std::move(ownBoards)) {}
  ~OutfitSharing();  // waits for what is being read
  OutfitSharing(const OutfitSharing&) = delete;
  OutfitSharing& operator=(const OutfitSharing&) = delete;

  // The official server, for a party there, which takes and hands out what players wear (docs/plans/online-mod-outfits.md). One
  // question of each kind at a time.
  struct Server {
    u8 slot = 0;  // this player's
    std::function<void(const std::string& what, std::vector<u8> packed)> send;  // nothing packed: takes it away again
    std::function<std::optional<std::string>()> sent;                           // once: empty if it has it, else why not
    std::function<void(u8 slot)> get;
    std::function<std::optional<std::vector<u8>>()> got;                         // once: empty if it hasn't it
  };

  // Every frame; without a party what came is forgotten. `on`: this player wants to share. Says what each of the others is
  // shown in (Party::Show).
  // `server`: null over a direct connection.
  void Update(online::Party* party, bool on, double now, const Server* server = nullptr);
  // Whether somebody in the party has an outfit or a board from a mod on, so that it is worth asking.
  static bool Wanted(const online::Party& party);

  // What others wear of a game's, for Content::SetModOutfits beside this player's own.
  std::vector<online::ModOutfit> Of(const std::string& gameId) const;
  std::vector<online::ModBoard> Boards(const std::string& gameId) const;
  // Another number whenever that changes.
  u32 Revision() const { return revision_; }

private:
  // Reads the pictures of a character and of the boards of their game, and then packs an outfit's or puts one that was sent over them.
  struct Job {
    std::string characterId, clothes, looks, boardGame;  // clothes: Content::LoadPainted; the pieces from mods over them, to be packed; the last where their board is a mod's of another game than theirs
    std::unique_ptr<online::Content> content, boardContent;  // null if the character's own pictures are known
    std::shared_ptr<const std::vector<online::OutfitTexture>> textures;
    std::map<std::string, std::string> files;     // to be packed
    std::string hash;                             // of what was sent, else empty
    std::string key;                              // for `sent_`
    net::PlayerId who = net::kNobody;             // who sent it
    bool server = false;                          // through the server, whose limits hold; `hash` is to be checked then, or worked out
    std::vector<u8> packed;                       // to or from
    std::shared_ptr<std::map<std::string, Image>> images;  // null if it can't be used
  };
  void Start(Job job);
  static void Work(Job& job);
  void Finish();

  MakeContent makeContent_;
  OwnOutfits own_;
  OwnBoards ownBoards_;
  std::unique_ptr<online::OutfitExchange> exchange_;
  std::string mineCharacter_, mineOutfit_;  // what `exchange_` has, or is being made ready for it
  std::map<std::string, bool> has_;         // outfits and boards of others, with whose they are: whether this player's mods have them
  std::map<std::string, std::shared_ptr<const std::vector<online::OutfitTexture>>> textures_;  // by character, clothes and board's game
  struct Sent {
    std::string characterId, boardGame, hash;
    std::shared_ptr<const std::map<std::string, Image>> images;
  };
  std::map<std::string, Sent> sent_;  // by whose pictures they are and hash, so that nobody can spoil another's by offering it as something else

  // With the server.
  std::function<void(const std::string&, std::vector<u8>)> send_;  // null: over a direct connection
  std::string sending_, sendingHash_;                             // on its way there; whose pictures
  std::string wornSeen_;
  double wornSince_ = 0.0, sendAgain_ = -1.0;  // the latter: when it had no room; below 0: not
  bool there_ = false;                         // it has something of this player's
  std::optional<online::OutfitExchange::ToGet> getting_;
  u32 revision_ = 0;

  Job job_;  // the thread's until `done_`
  std::thread thread_;
  std::atomic<bool> done_{false};
};

}  // namespace ssx::app
