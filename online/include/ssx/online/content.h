#pragma once

#include "ssx/audio/stage.h"
#include "ssx/core/image.h"
#include "ssx/online/board.h"
#include "ssx/online/content_id.h"
#include "ssx/online/course.h"
#include "ssx/online/dressing_room.h"
#include "ssx/online/figure.h"
#include "ssx/online/loading.h"
#include "ssx/online/options.h"
#include "ssx/online/outfit.h"
#include "ssx/online/sounds.h"
#include "ssx/online/things.h"

#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ssx::online {

// Where the players of a party stand together before an event, as their lobby shows it. Nobody rides there: of the course
// only what is seen matters.
struct WaitingRoom {
  Course course;
  CameraView camera;  // for a picture 16:9; the riders' side of it is right of the middle, as the lobby's rows are on its left
  struct Place {
    Vec3 at;             // where their feet are
    float facing = 0.0f;  // radians around z, from +x towards +y
  };
  Vec3 middle;       // what the camera can be turned around
  float lowest = 0.0f, highest = 0.0f;  // the least and the most it can look down from there, radians; the same for one that stays where it is
  // A part of the room that is left out while it would be between the camera and who is in there.
  struct Wall {
    i32 thing = -1;  // of the course
    Vec3 at, out;    // a place on it, and the way out through it
    // Whether it is, with the camera at `eye`; `was`: whether it was until now, so that it doesn't come and go.
    bool InTheWay(Vec3 eye, bool was) const {
      constexpr float kMargin = 0.15f;  // m
      return Dot(eye - at, out) > (was ? -kMargin : kMargin);
    }
  };
  std::vector<Wall> walls;
  ThingsNow things;  // how the course's things stand there; empty for just as they are in it
  // Whether it hangs in the sky of the course that is chosen, even in that of another game's, or is a world of its own.
  bool underCourseSky = false;
  // Where the chosen course's picture can be shown (OnScreen), for one of another game, which this one has nothing of.
  struct Screen {
    i32 texture = -1;     // in Course::textures, to be replaced; -1 for none
    float aspect = 1.0f;  // its width over its height
  };
  Screen screen;
  Vec3 origin;  // what Standing::Ways are measured from
  std::vector<Place> places;  // to just stand at, for whoever has no way of their own to wait there

  // For a room that is on its way somewhere: how that shakes the camera and what is heard of it, over and over.
  struct Ride {
    float seconds = 0.0f;  // one round; 0 for a room that stands still
    struct Moment {
      float up = 0.0f;    // m
      float roll = 0.0f;  // radians, as CameraView::roll
    };
    std::vector<Moment> moments;  // evenly spread over the round
    struct Sound {
      std::shared_ptr<const audio::Patch> patch;
      float volume = 1.0f;
      float from = 0.0f, to = 0.0f;  // seconds; one that takes the whole round just goes on
    };
    std::vector<Sound> sounds;
  };
  Ride ride;
};

// The most players of one machine, who share its window.
inline constexpr size_t kMostPlayersHere = 4;

// What a game brings to SSX Online from the player's own install: its courses, its riders and
// what they wear. One implementation per game, in online/src/<title>/. The engine and the app only ever see this.
// One of the pictures that a character is dressed in, for who paints them another outfit.
struct OutfitTexture {
  std::string path;  // in the install, as a mod has it (docs/plans/mod-format.md): files/<path>
  std::string name;  // what of them it is, such as "Suit"
  Image picture;     // as it is in the game, an alpha of 255 being opaque
  bool onlyRacing = false;  // not on the figure that stands in menus (Standing::Finer)
  std::string file = {};    // in a game whose characters choose each piece of clothing: this one's own name, as `name` is that of whatever is worn there
  // What its picture is called, in a mod and in what is sent.
  const std::string& Key() const { return file.empty() ? name : file; }
  bool part = false;        // others share it: only where it is opaque is for painting, and the rest is seen but stays
};

// An outfit that a mod of this player's brings for one of a game's characters: pictures in place of some of what they wear. In a
// game whose characters choose each piece of clothing (Content::OpenClothes) it is one of those, painted.
struct ModOutfit {
  std::string id;         // of printable characters without spaces, the same wherever that mod is
  std::string character;  // as in the names of their files
  std::string name;       // for the player
  std::map<std::string, std::string> pictures;  // PNG files by OutfitTexture::Key, with the colours as in the game's own
  int piece = -1;  // which one it is painted over, by the game's own number, with one picture, kPiecePicture
  std::string icon = {};  // of such a piece: a PNG file for the lists of clothes, with colours up to 255; empty for that of the game's own
  std::shared_ptr<const std::map<std::string, Image>> images = {};  // or these, of somebody else's (OutfitExchange)
};

inline constexpr const char* kPiecePicture = "Piece";

// A board that a mod of this player's brings for a game's riders.
struct ModBoard {
  std::string id;       // as with outfits, and without '+'
  std::string name;     // for the player
  int type = 0;         // which of Content::BoardTypes
  std::string picture;  // a PNG file, with the colours as in the game's own
  std::shared_ptr<const Image> image = {};  // or this, of somebody else's (OutfitExchange)
};

// What a game has for riders of any game to stand on: the boards of one of its riders.
struct RidersBoards {
  struct Board {
    std::string id;  // "<rider>/<which>", for Content::LoadRiderBoard
    std::string name;
    std::string type;  // as at the end of a BoardType's id; empty in a game without types
  };
  std::string name;  // whose
  std::vector<Board> boards;
};

class Content;
// A game whose boards can be chosen.
struct BoardGame {
  std::string name;  // for the player
  std::shared_ptr<const Content> content;
};

class Content {
public:
  virtual ~Content() = default;

  // The game's id, which starts all of its content ids.
  virtual const char* GameId() const = 0;

  // Reads a course by its id. False (with `error`) if the game has no such course or its files can't be read. Slow;
  // safe to call from any thread, one call at a time.
  virtual bool LoadCourse(std::string_view id, Course& out, std::string* error) const = 0;
  // What there is to tell about a course before it is there, for loading screens. Safe to call from any thread, like LoadCourse.
  virtual CourseFacts Facts(std::string_view /*id*/) const { return {}; }
  // How many players of one machine its courses can be ridden by, each with a camera of their own.
  virtual size_t Players() const { return 1; }
  // The same for one kind of event: a course can have parts that only some events go through, which the others needn't
  // read. Unless the game says otherwise, all of it.
  virtual bool LoadCourseFor(std::string_view id, EventKind /*kind*/, Course& out, std::string* error) const { return LoadCourse(id, out, error); }
  // The same for a rider. An empty id gives the one the game has for who picks none.
  // `outfit` is from a Wardrobe, maybe somebody else's: what isn't known here is left out of it.
  virtual bool LoadCharacter(std::string_view id, std::string_view outfit, Character& out, std::string* error) const = 0;
  // Whether its characters can be painted with LoadPainted.
  virtual bool CanPaint() const { return false; }
  // The brightest that a colour of its characters' textures gets, which is white on them: pictures to paint on have it
  // at 255. The light on its courses and in its waiting room is made for that, so another game's characters are painted for it there (Repaint).
  virtual u8 PaintWhite() const { return 255; }
  // LoadCharacter in what they wear unless something else is chosen, or in `clothes` (OpenClothes) in a game that has those, with some of
  // its pictures (by OutfitTexture::path) changed for others, of any size. `textures` gets all there are to change, as the game has them: what they wear, not
  // their board, which isn't part of an outfit (the owner's decision). Where they choose each piece of clothing, `clothes` can say which
  // is to be painted, as OpenClothes gives them: then `textures` is that one's alone.
  virtual bool LoadPainted(std::string_view /*id*/, std::string_view /*clothes*/, const std::map<std::string, Image>& /*paint*/, Character& /*out*/, std::vector<OutfitTexture>& /*textures*/, std::string* error) const {
    if (error) *error = "its game's riders can't be painted yet";
    return false;
  }
  // The pieces of clothing that can be painted, to choose one from as in OpenWardrobe but without boards or anything else that isn't
  // part of an outfit. What is pressed is put on and is the one from then on, which Outfit says too; it stays on when another is chosen.
  // Null in a game whose characters have whole outfits instead, or with `error` for who has nothing else to wear.
  virtual std::unique_ptr<Wardrobe> OpenClothes(std::string_view /*id*/, std::string_view /*clothes*/, std::string* /*error*/) const { return nullptr; }
  // The types of boards its riders have that can be painted by themselves with LoadBoard; what is made fits every board of its type.
  virtual std::vector<BoardType> BoardTypes() const { return {}; }
  // Such a board (BoardOf) with a picture of the game's to begin from; `paint` and `textures` as with LoadPainted.
  virtual bool LoadBoard(std::string_view /*typeId*/, const std::map<std::string, Image>& /*paint*/, Figure& /*out*/, std::vector<OutfitTexture>& /*textures*/, std::string* error) const {
    if (error) *error = "its game's boards can't be painted yet";
    return false;
  }
  // What mods have for its characters: in their wardrobes beside the game's own, and worn by whoever has it on. An outfit text
  // names it, so in a party only players with the same mod see it, or to whom it was sent (OutfitExchange); the others see the game's that is under it. Before
  // anything is loaded.
  virtual void SetModOutfits(std::vector<ModOutfit> /*outfits*/) {}
  // The same for boards, which go with any of its riders who have boards of their own.
  virtual void SetModBoards(std::vector<ModBoard> /*boards*/) {}
  // Its riders' boards, for anybody to stand on, and one of them by itself (BoardOf), as it lies under somebody who
  // doesn't ride goofy. Reads files, as LoadCharacter does.
  virtual std::vector<RidersBoards> Boards() const { return {}; }
  virtual bool LoadRiderBoard(std::string_view /*id*/, Figure& /*out*/, std::string* error) const {
    if (error) *error = "its game has no boards";
    return false;
  }
  // The games whose boards its own riders can choose besides theirs, itself maybe among them. An outfit's text names one and what type
  // it is ridden as, so whoever doesn't have that game sees the rider's own, and the ride is the same. Before anything is loaded.
  void SetBoardGames(std::vector<BoardGame> games) { boardGames_ = std::move(games); }
  const std::vector<BoardGame>& BoardGames() const { return boardGames_; }
  // The clothes there are for somebody, with `outfit` on. Null (with `error`) for who has none to choose from.
  virtual std::unique_ptr<Wardrobe> OpenWardrobe(std::string_view id, std::string_view outfit, std::string* error) const = 0;
  // Has a character that this read stand there, to be looked at. Null if that can't be. Slow, as LoadCharacter is, and
  // like it can be called on a thread of its own.
  virtual std::unique_ptr<Standing> Stand(const Character& character, std::string* error) const = 0;
  // Where they are dressed as in their own game (dressing_room.h), where that one has a place for it. Slow, as
  // LoadCharacter is, and like it can be called on a thread of its own.
  virtual bool HasDressingRoom() const { return false; }
  virtual std::unique_ptr<DressingRoom> LoadDressingRoom(std::string_view /*id*/, std::string* /*error*/) const { return nullptr; }
  // Reads nothing of a course but the sky over it, which another game's waiting room can hang in (HangIn): Course::sky with
  // what it needs, and as the fog's colour what is seen where the sky ends. Two that look the same have the same
  // Course::id. Slow, as LoadCourse is.
  virtual bool LoadSky(std::string_view /*courseId*/, Course& /*out*/, std::string* error) const {
    if (error) *error = "its game can't tell its skies";
    return false;
  }
  // The voices of this game's riders for a race by another game's rules. `riders` are the characters' ids by their numbers in
  // the race, those of other games as well. With `course`, one of this game's, its announcer speaks there too. Null (with
  // `error`, or without if there is nothing to say) for none. Slow, as
  // LoadCharacter is.
  virtual std::unique_ptr<RiderVoices> LoadVoices(std::span<const std::string> /*riders*/, std::string_view /*course*/, std::string* /*error*/) const { return nullptr; }
  // Reads the place where a party waits, with what is seen outside of it as at a course of this game's; for another's,
  // or none, it is as the game likes. Two that look the same have the same Course::id. False for a game that has none,
  // whose lobby then lists the players. Slow, as LoadCourse is.
  virtual bool LoadWaitingRoom(std::string_view /*courseId*/, WaitingRoom& /*out*/, std::string* error) const {
    if (error) *error = "its game has no waiting room";
    return false;
  }

private:
  std::vector<BoardGame> boardGames_;
};

// Puts the board of another game's that somebody chose (Character::otherBoard) under them, as LoadCharacter gave them. `content` is
// theirs. Without that game they keep the one they have.
void RideOtherBoard(const Content& content, Character& character);

// LoadCharacter and Stand in one: `out` gets the figure that goes with how they stand (Standing::Finer), not the one to
// ride with. Null (with `error`) if either can't be.
std::unique_ptr<Standing> LoadStanding(const Content& content, std::string_view id, std::string_view outfit, Character& out, std::string* error);

// The same for one that LoadPainted gave.
std::unique_ptr<Standing> StandUp(const Content& content, Character& character, std::string* error);

}  // namespace ssx::online
