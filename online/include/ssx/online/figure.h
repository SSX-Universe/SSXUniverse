#pragma once

#include "ssx/core/image.h"
#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/online/placement.h"

#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Somebody on the course, in the engine's own terms: a skin over bones. Where the bones are is up to the style of play,
// which also knows how to move them.
namespace ssx::online {

struct FigureVertex {
  Vec3 position;  // as the figure is modelled, in metres
  Vec3 normal;
  Vec2 uv;
  std::array<u8, 3> bones{};  // up to three bones pull it along, by these shares, which add up to 1
  std::array<float, 3> shares{1.0f, 0.0f, 0.0f};
};

// Triangles of one texture. Both sides are drawn.
struct FigurePart {
  i32 texture = -1;  // in Figure::textures, or -1 for plain white
  bool seeThrough = false;
  bool underfoot = false;  // what they stand on: it has no shadow of its own while it is on the ground
  bool binding = false;    // of that, what holds their feet: made for this board, so another one goes without (StandOnBoard)
  // A picture it mirrors (in Figure::textures, or -1 for none), as a sphere would show what is around, tinted by its light
  // and added: as much as `shineBy`, and with `shinesByAlpha` as much as its texture is opaque too.
  i32 shine = -1;
  bool shinesByAlpha = true;
  float shineBy = 1.0f;
  u32 firstIndex = 0;
  u32 indexCount = 0;
};

// A way the skin can be bent besides by its bones, such as a board's flex or a smile: how far it moves some vertices.
struct FigureShape {
  struct Shift {
    u32 vertex = 0;
    Vec3 by;  // metres
  };
  std::vector<Shift> shifts;
};

struct Figure {
  std::vector<Placement> intoBones;  // for each bone, from the space the figure is modelled in to the bone's own
  std::vector<FigureVertex> vertices;
  std::vector<u32> indices;
  std::vector<FigurePart> parts;
  std::vector<FigureShape> shapes;
  std::vector<Image> textures;  // at half their brightness, as kLightOne has it
};

// What a figure's bones are, as far as people are alike in every game, so that one game can move another's characters
// (Style::AdaptCharacter). As they are modelled they stand and face along -y, z up, with their left at +x.
enum class BodyPart : u8 {
  Other,  // hair, a backpack: goes along with the bone it hangs on
  Hips, LowerBack, Chest, Neck, Head,
  LeftCollar, LeftUpperArm, LeftForearm, LeftHand, RightCollar, RightUpperArm, RightForearm, RightHand,
  LeftThigh, LeftCalf, LeftFoot, RightThigh, RightCalf, RightFoot,
  Board,  // modelled lying along x with its top up
  Count
};
struct Anatomy {
  struct Bone {
    BodyPart part = BodyPart::Other;
    i32 parent = -1;  // the bone it hangs on, which comes before it; -1 for none
  };
  std::vector<Bone> bones;  // one for each of Figure::intoBones; empty if the game doesn't say
  float size = 1.0f;        // how large they are, 1 being as they are modelled
  bool goofy = false;       // rides with the right foot in front
  // Where the boots end and how high the board is, for one who is to ride as if they had others on than the figure shows.
  struct Stance {
    float sole = 0;  // the height of the soles, as they are modelled
    float deck = 0;  // how high the top of the board is over its joint, between the feet
  };
  std::optional<Stance> stance;
};

// How a game's characters move: its animations, for its own style of play, which is the only one that can look inside.
class Moves {
public:
  virtual ~Moves() = default;
  virtual const char* GameId() const = 0;
};

// What is out of the ordinary about how a piece of a character goes together with somebody else's (MakeCharacter), as their own game knows it. Most need none:
// a rule that suits all pieces belongs in there.
struct PieceNote {
  BodyPart at = BodyPart::Other;  // Neck, Hips, or a hand or a foot of either side
  bool sewn = true;               // whether something can be sewn to it there; not to bare bones
  bool loose = false;             // trousers that stand far off at the waist, as something of their own hung over them: they are drawn in
  // At the hips: where a body that is all of one piece is parted, as along its belt, in m over the hips at the front and at the back. Otherwise it goes by its bones.
  struct Cut {
    float front = 0, back = 0;
  };
  std::optional<Cut> cut;
  bool closed = true;             // whether its openings there are closed; what is seen through anyway has none
};

// A character as a game's content brings them.
struct Character {
  std::string id;    // "<game>/rider/<name>"
  std::string name;  // for the player
  Figure figure;
  std::vector<Figure> simpler;  // on the same bones, for farther away: each simpler than the one before; which when, Riders::Detail says
  std::shared_ptr<const Moves> moves;
  Anatomy anatomy;
  std::string otherBoard;  // another's that they chose to stand on, for RideOtherBoard: "<game>/<rider>/<which>"; empty for the one in the figure
  std::string boardType;   // how what they stand on is ridden, as at the end of a BoardType's id, for a game that has the same type; empty if theirs has no types
  std::string wears;  // what that one has on, which says more in their own game than how they look: which board they ride, and which special tricks they have
  std::string as;  // whose rider's id a game goes by for how they ride and sound; empty: their own. For one that was made: whose body they have
  std::vector<PieceNote> notes;
  // The last part of that.
  std::string_view Key() const {
    const std::string_view who = as.empty() ? id : as;
    return who.substr(who.rfind('/') + 1);
  }
};

// Makes a figure from a game whose white is `white` as bright as those of one whose white is `wanted` (Content::PaintWhite),
// for that one's light.
void Repaint(Figure& figure, u8 white, u8 wanted);

// How somebody stands: what their anatomy says, else as their figure is modelled.
Anatomy::Stance StanceOf(const Character& c);

// Checks every index in a figure. Content comes from files, so nothing is drawn without this.
bool ValidFigure(const Figure& figure, std::string* error);
// The same for what goes with one: an anatomy that has every part once but for BodyPart::Other.
bool ValidAnatomy(const Anatomy& anatomy, const Figure& figure, std::string* error);

// The figure's skin with its bones at `bones` on the course and as much of each shape as `shapes` says (0 to 1), lit by `light`, as seen from `eye`. `rim` is how bright its
// edges glow. `out` gets one vertex for each of the figure's.
void PoseFigure(const Figure& figure, std::span<const Placement> bones, std::span<const float> shapes, const LightAround& light, float rim, Vec3 eye, CourseVertex* out);

}  // namespace ssx::online
