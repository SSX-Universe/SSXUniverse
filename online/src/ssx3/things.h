#pragma once

// The things of an SSX 3 course that something can happen to: signs that break, barriers to knock over, power-ups, boosts,
// rails that tip. What happens is up to the course's own scripts and the game's code for them (game/object, game/wscript);
// here are the records that work on, made from the player's files, and a race's things as they are now.
//
// Ported from the SSX 3 decomp: wscript/wscriptcache.cpp (the script file), world/chunkresolve.cpp and .h (models, things,
// paths), intersect/bxtree.cpp (trees of balls), main/focusman.cpp (what riders are near to)
#include "bytes.h"
#include "scripts.h"
#include "ssx/online/course.h"
#include "ssx/online/ground.h"
#include "ssx/online/things.h"

#include "common.h"
#include "camera/trigger/cameratriggerman.h"
#include "object/instancenode.h"
#include "object/particledata.h"
#include "object/spline3d.h"
#include "object/worldrecords.h"

#include <array>
#include <functional>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ssx::online::ssx3 {

// The game's effect pictures, which scripts name by number.
inline constexpr size_t kEffects = 43;
inline constexpr i32 kFirstHaloEffect = 37;

// What a script's particle call describes (tParticleData), from something at `stands`. `picture` gives an effect's, or -1.
// It has no textures if none of them is known.
online::CourseEmitter EmitterFrom(const ScriptCall& call, const online::Placement& stands, const std::function<i32(i32)>& picture);

// What of a course never changes, made with it.
class SceneThings final : public online::CourseDetails {
public:
  const char* GameId() const override { return "ssx3"; }

  // First every section's script file, which is kept, then Choose.
  void AddScripts(u32 section, const std::vector<u8>& file);
  // Finds what has a script for being hit, and all that their scripts name.
  void Choose(const SceneScripts& scripts);
  bool Has(u32 id) const { return chosen_.contains(id); }
  // The effects their scripts may ask for.
  const std::unordered_set<i32>& Effects() const { return effects_; }

  // One of the chosen, from its record, its model's and that of the shapes it is tested by (empty for none); all of them have
  // to stay until then only. `index` is its place in Course::things, in order. False if it is damaged.
  bool Add(u32 index, u32 id, const Bytes& record, u32 modelId, const Bytes& model, const SceneScripts& scripts, const Bytes& shapes);
  // A part of the last one added that can be met. The shape is in metres.
  void AddSolid(u32 mesh, online::CourseSolid solid, const online::SolidShape& shape);
  void AddPath(u32 id, const std::vector<u8>& data, SceneScripts::Spline about);
  // Where the camera is another for a while. Those for replays are left out.
  void AddCameraZones(const std::vector<u8>& file);
  const std::vector<game::tCameraTrigger>& CameraZones() const { return zones_; }
  void SetRail(u32 pathId, u32 rail) { rails_[pathId] = rail; }
  void SetEffect(i32 number, i32 texture) { pictures_[static_cast<size_t>(number)] = texture; }
  // The places on the course that sound: each section's file of them, and where the things they belong to stand (cm).
  void AddSounds(const std::vector<u8>& file) { soundFiles_.push_back(file); }
  void SetStands(u32 id, std::array<float, 3> at) { stands_[id] = at; }
  const std::vector<std::vector<u8>>& SoundFiles() const { return soundFiles_; }
  const std::unordered_map<u32, std::array<float, 3>>& Stands() const { return stands_; }

private:
  friend class LiveThings;
  struct Program {
    u32 file = 0;
    size_t chunk = 0;
  };
  struct Model {
    game::tModelRecord record;
    std::vector<game::tMeshHeirarchyRecord> nodes;
    std::vector<game::tMeshRecord> meshes;
    std::vector<game::t4Matrix> matrices;
    struct Animation {
      game::tAnimRecord record;
      std::vector<game::tChannelID> ids;
      std::vector<game::tChannelRecord> channels;
      std::vector<std::vector<game::tSegmentRecord>> segments;
    };
    std::vector<std::unique_ptr<Animation>> animations;
  };
  struct Thing {
    game::tInstanceRecord record;
    game::tCollideRecord collide;
    std::array<int, 6> programs;
    bool counts = false;  // whole enough to do anything
  };
  struct Path {
    game::tSplineRecord record;
    std::vector<game::cSplineSegment> segments;
  };
  struct SolidOf {
    u32 thing = 0, mesh = 0;
  };
  int ProgramOf(u32 id, u32 which);
  int ProgramIn(u32 file, u32 program);
  std::array<int, 6> ProgramsOf(u32 id);
  const Model* ModelOf(u32 id, const Bytes& d);

  std::vector<std::vector<u8>> files_;
  std::vector<std::vector<u8>> soundFiles_;
  std::unordered_map<u32, std::array<float, 3>> stands_;
  std::unordered_map<u32, u32> fileOf_;  // of sections
  std::vector<Program> programs_;
  std::vector<int> missions_;  // the mountain's challenges' programs for when something about them changes
  std::unordered_map<u64, int> programAt_;
  std::unordered_set<u32> chosen_;
  std::unordered_set<i32> effects_;
  std::unordered_map<u32, std::unique_ptr<Model>> models_;
  std::vector<std::unique_ptr<game::tSphTreeInfo>> trees_;
  std::vector<std::unique_ptr<Thing>> things_;
  std::unordered_map<u32, u32> thingAt_;
  std::unordered_map<u32, std::unique_ptr<Path>> paths_;
  std::unordered_map<u32, u32> rails_;
  std::vector<game::tCameraTrigger> zones_;
  std::vector<online::SolidShape> shapes_;
  std::vector<online::CourseSolid> solids_;
  std::vector<SolidOf> solidOf_;
  std::array<i32, kEffects> pictures_ = [] {
    std::array<i32, kEffects> none;
    none.fill(-1);
    return none;
  }();
};

// The things of one race. The game's code reaches them through its cSSXApp, which has to be set up and entered before
// anything here is called.
class LiveThings final : public game::cWorld {
public:
  LiveThings(const SceneThings& scene, size_t rails);
  ~LiveThings() override;

  const SceneThings& Scene() const { return scene_; }
  // What the scripts are told (IsGameMode, IsGameEvent): a race unless set.
  void SetGameMode(int mode, int event) { mode_ = mode, event_ = event; }
  void Begin();   // as if riders were near all of them
  void Update();  // a step, before the riders'
  void Settle();  // after something may have happened to them
  const online::ThingsNow& Now() const { return now_; }

  // What of them can be met, and whose it is: the numbers are those of Solids()'s solids.
  const online::Ground& Solids() const { return solids_; }
  game::tInstanceRecord* Thing(i32 solid) { return &things_[scene_.solidOf_[static_cast<size_t>(solid)].thing]; }
  int Mesh(i32 solid) const { return static_cast<int>(scene_.solidOf_[static_cast<size_t>(solid)].mesh); }
  // The course's rails that are away, a 1 for each, and those that go along with things.
  std::span<const u8> RailsGone() const { return railsGone_; }
  void EnableRail(u32 pathId, bool on);
  std::vector<game::cRailModifier*> rails;
  // Those that pull riders in are met by their box.
  template <typename Use> void ForMagnets(Use&& use) {
    for (const u32 i : busy_) {
      if (things_[i].m_pActiveNode && things_[i].m_pActiveNode->hasIntersect()) use(things_[i]);
    }
  }

  game::tInstanceRecord* getInstanceResource(game::tResourceID id) override;
  game::tSplineRecord* getSplineResource(game::tResourceID id) override;
  void run(int program) override;
  void sound(game::tInstanceRecord*, int, int, int) override {}  // not to be heard yet

private:
  int mode_ = 0, event_ = 0;
  void Focus();
  void Show(u32 index);
  void ShowEffects();

  const SceneThings& scene_;
  std::vector<game::tInstanceRecord> things_;
  std::vector<game::tCollideRecord> collides_;
  std::vector<bool> near_;
  std::vector<int> shownFlags_;  // as they were when last shown
  std::vector<u32> busy_;        // those with a node
  std::vector<std::vector<u32>> solidsOf_;
  std::vector<u8> railsGone_;
  online::Ground solids_;
  online::ThingsNow now_;
  std::unordered_map<int, online::CourseEmitter> emitters_;  // of what is in the air
  std::vector<game::t4Matrix> mats_;
  int ticks_ = 0, depth_ = 0;
  bool starting_ = true;
};

}  // namespace ssx::online::ssx3
