#pragma once

#include "ssx/online/outfit_share.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <thread>
#include <utility>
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
    // Which it has, by slot and hash: it takes some off again, for who isn't trusted once strangers can come in.
    std::function<void()> list;
    std::function<std::optional<std::vector<std::pair<u8, std::string>>>()> listed;  // once
    bool open = false;  // strangers can come in, as far as this player's game knows: when that changes it is asked at once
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
  // What others painted that was shown here in this party, as the server gave it, the latest first: to report it, also once they left.
  struct Seen {
    int number = 0;  // another for each
    std::string name, characterId;  // whose, as they were called then
    std::string what, hash;
    std::vector<u8> packed;
  };
  const std::vector<Seen>& SeenHere() const { return seen_; }
  Seen Report(int number);  // takes it out of those, and shows the default outfit of whoever has it on; nothing for another number
  // Once: the server doesn't show to these others what this player painted, as it doesn't trust them with that yet.
  bool TakeNotTrusted() { return std::exchange(notTrusted_, false); }
  // Another number whenever that changes.
  u32 Revision() const { return revision_; }

private:
  using Pictures = std::map<std::string, Image>;  // by OutfitTexture::Key
  // Somebody of a game's with something from mods on: the character themself, or whom a piece of one that was made is from
  // (online::Recipe), of which there can be several.
  struct Source {
    std::string characterId, clothes, looks, boardGame;  // clothes: Content::LoadPainted; the pieces from mods over them, to be packed; the last where their board is a mod's of another game than theirs
    bool boards = true;                                  // whether their board is to be seen
    std::unique_ptr<online::Content> content, boardContent;  // null if the character's own pictures are known
    std::map<std::string, std::string> files;                // to be packed
  };
  // Reads the pictures of characters and of the boards of their games, and then packs an outfit's or puts one that was sent over them.
  struct Job {
    std::string what;  // WhatOf
    std::vector<Source> sources;
    std::shared_ptr<const std::vector<online::OutfitTexture>> textures;
    std::string hash;                             // of what was sent, else empty
    std::string key;                              // for `sent_`
    net::PlayerId who = net::kNobody;             // who sent it
    bool server = false;                          // through the server, whose limits hold; `hash` is to be checked then, or worked out
    std::vector<u8> packed;                       // to or from
    std::vector<std::shared_ptr<const Pictures>> images;  // of each source; none if it can't be used
  };
  void Start(Job job);
  static void Work(Job& job);
  static bool ReadOwn(Source& source, std::vector<online::OutfitTexture>& textures);
  void Finish();

  MakeContent makeContent_;
  OwnOutfits own_;
  OwnBoards ownBoards_;
  std::unique_ptr<online::OutfitExchange> exchange_;
  std::string mineCharacter_, mineOutfit_;  // what `exchange_` has, or is being made ready for it
  std::map<std::string, bool> has_;         // outfits and boards of others, with whose they are: whether this player's mods have them
  std::map<std::string, std::shared_ptr<const std::vector<online::OutfitTexture>>> textures_;  // by character, clothes and board's game
  struct Sent {
    struct Of {
      std::string characterId, boardGame, id;  // id: of what this machine shows it as, in place of a mod's
      std::shared_ptr<const Pictures> images;
    };
    std::vector<Of> of;  // in the order of the sources
  };
  std::map<std::string, Sent> sent_;  // by whose pictures they are and hash, so that nobody can spoil another's by offering it as something else

  // With the server.
  std::function<void(const std::string&, std::vector<u8>)> send_;  // null: over a direct connection
  std::string sending_, sendingHash_;                             // on its way there; whose pictures
  std::string wornSeen_;
  double wornSince_ = 0.0, sendAgain_ = -1.0;  // the latter: when it had no room; below 0: not
  bool there_ = false;                         // it has something of this player's
  std::optional<online::OutfitExchange::ToGet> getting_;
  bool notTrusted_ = false, open_ = false;
  double listAgain_ = 0.0;
  std::vector<online::OutfitExchange::ToGet> listing_;  // what of others' was here as it was asked,
  std::vector<Seen> seen_;
  int seenEver_ = 0;
  bool refused_ = false, raced_ = false;  // not trusted with it so far; a race was on
  // What was refused, to try again by itself in the lobby: they may be trusted by now, which nobody tells this machine.
  std::string refusedWhat_;
  std::vector<u8> refusedPacked_;
  double refusedAgain_ = 0.0;
  std::string listingMine_;                             // and the hash of what it had of this player's
  u32 revision_ = 0;

  Job job_;  // the thread's until `done_`
  std::thread thread_;
  std::atomic<bool> done_{false};
};

}  // namespace ssx::app
