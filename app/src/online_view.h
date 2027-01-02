#pragma once

#include "loading_view.h"
#include "pad_owners.h"
#include "pad_tracker.h"
#include "wire_check.h"

#include "ssx/core/math.h"
#include "ssx/launcher/race_info.h"
#include "ssx/launcher/settings.h"
#include "ssx/online/records.h"
#include "ssx/online/content.h"
#include "ssx/online/course_map.h"
#include "ssx/online/course_renderer.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/ghost.h"
#include "ssx/online/hud.h"
#include "ssx/online/pace.h"
#include "ssx/online/party.h"
#include "ssx/online/replay.h"
#include "ssx/online/sounds.h"
#include "ssx/online/style.h"
#include "ssx/platform/audio.h"
#include "ssx/platform/event.h"
#include "ssx/render/button_images.h"
#include "ssx/render/canvas.h"
#include "ssx/rhi/device.h"
#include "ssx/ui/theme.h"

#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace ssx::app {

// An SSX Online event on the launcher's window: a race against the clock, computer riders or the others of a party. The course loads on a
// thread of its own while the window keeps drawing, then a countdown, the ride, and the time at the finish, from where A or
// Enter goes again. Start or Escape asks for the menu, which the app draws over it while it is paused; C changes between riding and a camera that flies
// anywhere.
//   riding      as the style of play has it, which gets the whole controller but for Start. The keyboard stands
//               in for one: W A S D the left stick, Y G H J the right one, the arrows the directional pad, Space, E, Q and F the buttons below,
//               left, right and above, I and K the left shoulder and trigger, O and L the right ones, R for Back
//   flying      left stick moves, right stick looks, triggers go down and up, A or RB is faster. On the keyboard: W A S D,
//               arrows, Q and E, Space; with the mouse, hold the left button to look
class OnlineView {
public:
  enum class State { Loading, Showing, Failed };

  // `contents` are the games that the course and the characters are from, one each. `opponents` are the characters of computer riders, who race along. With a `party` the race is everybody's who is in its round: it starts for all at once, never stands still and has the
  // others on the course. A `ghost` is an earlier run on this course to race against: it is ridden again while the race loads. The
  // party must outlive the view, and belongs to the same thread.
  // `guests` are further players at this window, each with a part of it. They are for races without a party or a ghost.
  // In a party only this player sees the ghost, and nobody hears of it.
  struct GuestSetup {
    u32 gamepad = 0;  // theirs alone
    std::string characterId, outfit;
  };
  OnlineView(rhi::Device& device, std::vector<std::unique_ptr<online::Content>> contents, std::unique_ptr<online::Style> style, std::string courseId,
             std::string characterId, std::string outfit, std::vector<std::string> opponents = {}, online::Party* party = nullptr, online::EventRules rules = {},
             std::optional<online::Ghost> ghost = std::nullopt, std::vector<GuestSetup> guests = {}, std::shared_ptr<const online::Replay> replay = nullptr);
  ~OnlineView();  // waits for a course that is still loading

  void OnEvent(const platform::Event& event);
  // Once a frame, before drawing.
  State Update(float dt);
  // Ready, but somebody else isn't yet: Update says Loading.
  bool Waiting() const { return waiting_; }
  // Loaded, but Update says Loading while the first pictures are made, which takes a graphics card much longer than any after
  // them. They are to be drawn, under whatever hides them.
  bool Shows() const { return state_ == State::Showing && !readying_; }
  // The played game's own loading screen, to be shown while Update says Loading. False if there is none.
  void SetLoading(std::unique_ptr<LoadingView> loading) { loading_ = std::move(loading); }
  void SetCharacterName(std::string name) { calledHere_ = std::move(name); }  // of one that the player made, before it is loaded
  bool DrawLoading(render::Canvas& canvas, Vec2 size, float dt);
  bool Readying() const { return state_ == State::Showing && readying_; }
  // While something is shown that everybody should see before the race: with a party it waits, ready as it is. `moves`: and
  // that moves, so what would hold the pictures up, giving the course to the graphics card, waits too.
  void Hold(bool on, bool moves) { held_ = on, heldStill_ = moves; }
  // The party's next race. False if it isn't on this course with these people, which takes a new view.
  bool NextRound();
  bool Spectates() const { return spectates_; }  // this player isn't in the party's race, and only looks on
  // Where this player's finishes are kept, and the best time so far comes from. It must outlive the view.
  void SetRecords(online::Records* records);
  // The folder that keeps the ghosts of the runs in those records, each as online::GhostFileName has it. With `raceBest` a run
  // that beats the ghost here is the ghost of the next race.
  // `races`: with what was heard of the others beside it, for a run in a party (online::RaceFileName).
  void KeepGhosts(std::string folder, bool raceBest, bool races) { ghostFolder_ = std::move(folder), raceBest_ = raceBest, keepsRaces_ = races; }
  // Takes each party's race that this player was in to its end, if there weren't too many riders. It must outlive the view.
  void KeepReplays(std::function<void(online::Replay)> keep) { keepReplay_ = std::move(keep); }
  const std::string& Error() const { return error_; }  // Failed
  bool LeaveRequested() const { return leave_; }  // only while it loads: after that the menu leaves
  bool TakeLeaveAsked() { return std::exchange(leaveAsked_, false); }  // they pressed Back once: in a party it takes another press
  bool TakeMenuRequest() { return std::exchange(menu_, false); }
  // Whose menu the next one is, 0 for the first player's; `AskedBy` is for a button that the app opens it with itself.
  bool HasGuests() const { return guests_ > 0; }
  // The guests' controllers, but for that of the player whose the menu is: it hears nothing of them.
  std::vector<u32> PadsWithoutMenu(size_t player) const;
  size_t TakeMenuPlayer() { return std::exchange(menuPlayer_, 0); }
  void AskedBy(const platform::Event& e) { menuPlayer_ = guests_ ? padOwners_.Of(e) : 0; }
  // Chosen on the results: back to where the event was set up, or out of it altogether.
  bool TakeLobbyRequest() { return std::exchange(lobby_, false); }
  bool TakeQuitRequest() { return std::exchange(quit_, false); }
  // How the players' controllers are to shake now, by their numbers: that of the first is the one last used, 0 for none.
  std::vector<std::pair<u32, online::Riders::Motors>> Rumble() const;
  // Paused, nothing moves and nothing but buttons being let go is heard of. A party's race goes on, with nobody at the controls.
  void SetPaused(bool paused);
  void Restart();  // the race from its start, and not paused
  // The pages of the course's map, for a player's menu, and one of them for them to pick a place on to ride on from. None where
  // there is no map, or while it is up already. A race that nobody else is in stands still meanwhile.
  std::vector<online::CourseMap::Page> MapPages(size_t player = 0) const;
  void OpenMap(const std::string& page, size_t player = 0);
  // Puts the camera somewhere (test runs).
  void SetCamera(const online::CameraView& view) { fixedView_ = std::make_unique<online::CameraView>(view); }
  // Rides by a script instead of the player, one step for every frame (test runs): "right@60-120,jump@200-230", with
  // the steps from and to which each is held: left, right, up and down are the left stick, the rest what the style has
  // a word for. "map-..." opens that page of the course's map, on which "pick-up", "pick-down", "pick-accept" and "pick-back"
  // press, with the steps counted from when it came up. "race" starts with the
  // countdown, rather than riding at once, and "follow" steers along the course, with a reset when
  // stuck; "fast" takes 20 steps a frame. False if it can't be read.
  void SetStart(online::Vec3 place, float yaw) { from_ = {place, {std::cos(yaw), std::sin(yaw), 0.0f}}; }
  bool SetScript(const std::string& script, size_t player = 0);

  // How loud it all is, every frame. The first time lets it be heard at all.
  void SetVolumes(float music, float effects, float voice);
  // What the player chose of how races look (Settings > Games > SSX Online), every frame.
  struct Look {
    float renderDistance = 1.0f;  // times what the games have
    bool fullRiderDetail = true;
    bool namesShowThrough = true;
    bool metricSpeed = false;
    bool ghost = true;  // the one raced against is seen, and how far off it is said
    bool sideBySide = false;  // two players of this machine are left and right, else one above the other
    float fieldOfView = 1.0f;  // times as much of the course across the picture as the played game shows
    std::vector<std::string> hud;  // what is chosen of the played game's Style::LookOptions, as online::Hud::SetLook has it
  };
  void SetLook(const Look& look);
  void SetDisplay(float brightness, float sharpness) { renderer_.SetDisplay(brightness, sharpness); }  // as CourseRenderer has it
  const char* GameId() const { return style_ ? style_->GameId() : ""; }  // whose style is played
  // The player's choice of button pictures, for the game's race display. They have to outlive the view.
  void SetButtons(render::ButtonImages* buttons) { buttons_ = buttons; }
  // The keyboard and mouse as the player has them for the played game (Style::Controls), and where they moved the controller's
  // buttons, as PadTracker takes them, and the layout (Riders::SetControlLayout). Every frame.
  void SetControls(std::vector<std::pair<platform::Key, std::string>> keys, std::vector<std::pair<platform::PadInput, platform::PadInput>> played, std::string layout) {
    layout_ = std::move(layout);
    if (riders_) riders_->SetControlLayout(layout_);
    controls_.SetKeys(std::move(keys));
    for (Other& other : others_) {
      if (other.guest) other.guest->controls.SetPadBindings(0, played);  // as the first player has them
    }
    controls_.SetPadBindings(0, std::move(played));
  }
  // As PadTracker takes it, for everybody at this window.
  void SetStickSensitivity(float sensitivity) {
    controls_.SetStickSensitivity(sensitivity);
    for (Other& other : others_) {
      if (other.guest) other.guest->controls.SetStickSensitivity(sensitivity);
    }
  }
  // Keeps what there is to hear, step by step, and writes it to a WAV file at the end (test runs).
  void RecordSound(const std::string& path) { recordTo_ = path; }
  // Writes a finished run as a ghost to this file, or rides by a ghost as fast as it goes and logs how far off it gets (test
  // runs). The view has to be made with the ghost's own course, riders and rules.
  void RecordGhost(const std::string& path) { ghostTo_ = path; }
  // Shows this run again instead of a race, as its player saw it. The view has to be made with the run's own course, riders and rules.
  void Watch(online::Ghost run);
  bool Watching() const { return watching_; }
  // How this program rides: runs that finish here are of this riding, and one of another is shown from where its rider was.
  void SetRiding(online::RideVersions riding) { riding_ = riding; }
  // Rides the ghost that the view was made with as fast as it goes, seen and heard by nobody, to find out whether the run is what
  // it says. Update says Loading until there is a verdict, and nothing is raced.
  void Validate() { validating_ = true; }
  bool Validating() const { return validating_; }
  struct Verdict {
    online::Ghost run;               // as the file has it
    std::optional<double> time;      // at the finish now; nothing if it doesn't get there
    u32 points = 0;
    std::optional<double> partedAt;  // by the race's clock: from when on it goes another way than the run did
    bool Holds() const;
  };
  std::optional<Verdict> TakeVerdict() { return std::exchange(verdict_, std::nullopt); }
  void CheckGhost(online::Ghost ghost) { check_ = std::make_unique<online::Ghost>(std::move(ghost)); }
  // For test runs: also logs how this rider would look to somebody over such a connection.
  void CheckWire(const net::Trouble& trouble) { wire_ = std::make_unique<WireCheck>(trouble); }
  // A run of this player's that has just become their best here, of all or with that character.
  struct NewBest {
    std::string ghost;  // what it is kept as (online::GhostFileName)
    std::string characterId;
    bool ofAll = false;
    online::EventKind kind = online::EventKind::Race;
    double time = 0.0;
    u32 points = 0;
  };
  std::optional<NewBest> TakeNewBest() { return std::exchange(newBest_, std::nullopt); }
  // What is raced and how everybody is doing, and whether a player asks for it now by holding Tab or the right stick in.
  launcher::RaceInfo Info() const;
  bool InfoAsked() const;
  // The words over the picture, into the canvas.
  void DrawOverlay(render::Canvas& canvas, const ui::Theme& theme, Vec2 size);
  // Before the frame's render passes.
  void Prepare(rhi::CommandList& cl, const Rect& area, float dt);
  // The course in the backbuffer's `area`, in a pass of its own; nothing of the frame is kept.
  void Draw(rhi::CommandList& cl, const Rect& area);

private:
  struct Pad {
    u32 id = 0;
    float axes[6] = {};  // by platform::GamepadAxis
    int leans = 0;       // the left stick, for menus: -1 up, 1 down
    bool down[16] = {};
  };
  Pad& FindPad(u32 id);
  struct Other;
  PadTracker controls_;  // what is held, for riding
  std::string layout_;
  online::FreeCameraInput ReadInput() const;
  struct Held {
    std::string what;
    i32 from = 0, to = 0;
  };
  // Who rides by what: a player's script, or their controls.
  struct Driver {
    const std::vector<Held>& script;
    const PadTracker& controls;
    const online::RouteFollower* line;
    online::Vec3 followedFrom;  // where they were a while ago, to see that they are stuck
    const online::RiderState& state;
    const online::Race* race;
    bool onMap;  // and holds nothing for the ride
  };
  online::RideInput ReadRiding(const Driver& by) const;
  void Ride(float dt);
  void ReadyRace();  // makes the riders, and a race that starts once it can be drawn at once
  void StartRace();
  void ShowRiders(size_t player = 0);
  void StepLife(online::RidePhase phase, float waits);
  void PassCheckpoints();
  const online::ThingsNow& Things() const { return life_ ? life_->Things() : riders_->Things(); }
  double RaceClock() const { return startedAt_ + steps_ * style_->StepSeconds(); }  // a party's
  void DrawNames(render::Canvas& canvas, const ui::Theme& theme, Vec2 size);
  bool Hidden(online::Vec3 eye, online::Vec3 place);
  std::vector<online::GroundHit> blocks_;  // Hidden's, kept for its memory
  void DrawStandings(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) const;
  void DrawBoard(render::Canvas& canvas, const ui::Theme& theme, const Rect& part) const;
  std::string WhatNow() const;  // at the finish
  bool NextInLobby() const;
  std::string WaitsFor() const;  // before a party can race again; empty if it can
  u32 usedPad_ = 0;
  bool AtResults() const { return seats_[0].hud && seats_[0].hud->ShowsResults() && !spectates_ && race_ && race_->Phase() == online::RidePhase::Finished && !seats_[0].watched && (!guests_ || resultsUp_); }
  void Press(online::HudKey key);
  // After this player's finish: whom to watch of those still riding, 0 for nobody.
  bool StillRiding(size_t rider) const;
  void Spectate();
  void LookOn();
  void SpectateFrom(size_t player);
  bool Freeride() const { return rules_.kind == online::EventKind::Freeride; }
  online::RidePhase Phase(size_t player = 0) const;  // a player's at this window, as the race display, the sounds and the riding have it
  void RideOn(size_t player);
  void SetOffTo(size_t player, online::Vec3 place, online::Vec3 direction);
  bool MapUp(size_t player = 0) const { return seats_[player].map && seats_[player].map->Up(); }
  void StepMaps(float dt);
  void StepMap(size_t player, float dt);
  // Nothing moves: this machine's player has the menu or the map up, and is on their own.
  bool Halted() const { return !Live() && (paused_ || (!guests_ && MapUp())); }
  void Quieten();  // the sounds, while nothing moves
  void WatchNext(size_t player, int way);
  void RaceAgain();
  void Sound(const online::RiderState& now, online::RidePhase phase);
  void RecordSound(double seconds);  // for --online-record-sound
  void AskInfo(const platform::Event& e, const PadTracker& by);
  bool infoAsked_ = false;
  bool Scripted(std::string_view what) const { return Scripted(script_, what); }
  bool Scripted(const std::vector<Held>& script, std::string_view what) const;
  std::span<const render::CanvasImage> HudImages(const online::Hud& hud);
  void DrawHud(render::Canvas& canvas, size_t player, const Rect& part, std::vector<std::string> lines);
  void DrawMap(render::Canvas& canvas, size_t player, const Rect& part);
  online::HudView Told(size_t player, const online::RiderState& rider) const;  // what a player's display is told of the race
  void DrawRace(render::Canvas& canvas, const ui::Theme& theme, Vec2 size) const;
  float BetweenSteps() const;
  // What a player sees, 0 the first and the others after them, as others_ has them.
  const online::CameraView& View(size_t player = 0) const { return fixedView_ ? *fixedView_ : flying_ ? camera_.View() : player ? others_[player - 1].shown.camera : shown_.camera; }
  size_t Players() const { return flying_ || fixedView_ ? 1 : guests_ + 1; }
  // Their part of a picture of this size, in whole pixels.
  Rect PartOf(size_t player, Vec2 size) const;
  void DrawGuest(render::Canvas& canvas, const ui::Theme& theme, size_t player, const Rect& part) const;
  void OnGuestEvent(size_t player, const platform::Event& e);

  rhi::Device& device_;
  const online::Content* ContentOf(std::string_view id) const;  // null for a game that isn't here
  bool LoadCharacter(const std::string& id, const std::string& outfit, online::Character& out, std::string* why) const;

  std::vector<std::unique_ptr<online::Content>> contents_;
  std::unique_ptr<online::Style> style_;
  std::string courseId_, characterId_, outfit_;
  // Those in the race but this player: the party's others, or computer riders.
  struct Other {
    net::PlayerId id = net::kNobody;  // of a party
    std::string name, characterId, outfit;
    std::vector<i32> figures;  // in the renderer, from the finest down; none for the plain one
    size_t bones = 0;
    float nameSeen = 1.0f;     // 0 while they are behind something, if names don't show through
    std::shared_ptr<const online::Moves> moves;
    std::unique_ptr<online::Race> race;  // of one who is moved here
    // After the step before the last, after the last, and between the two as they are shown. `known` is false until there is
    // word of one whom another machine moves, who has `now` here too; a computer rider's is the riders' own.
    online::RiderState before, now, shown;
    bool known = false, heardOf = false;  // heardOf: there was word of them in this race
    online::RemoteRider ahead;  // in a replay: told what is still to come, for how they really stood
    std::optional<online::RiderState> stood;  // that, for this step, to be drawn alone
    online::ShownLeft left;  // on the race display
    bool hosted = false;  // a party's computer rider, moved here as this machine hosts it
    // Another player at this window; they come before everybody else.
    struct Guest {
      PadTracker controls;
      std::vector<Held> script;
      std::unique_ptr<online::RouteFollower> line;  // the script's
      online::Vec3 followedFrom;
      int leans = 0;  // the left stick, for the map: as Pad::leans
    };
    std::unique_ptr<Guest> guest;
    bool Here() const { return id == net::kNobody || hosted; }  // moved on this machine
  };
  bool TakesOver(const Other& other) const;
  void TakeOver(size_t which, const online::RiderState* at);
  const online::RiderState* Seen(const Other& other) const { return other.Here() || other.known ? &other.shown : nullptr; }
  struct Placed {
    std::string name;
    bool me = false, here = true;  // not here: left without a result (PartyMember::Counts)
    std::optional<double> time;  // at the finish
    float left = 0.0f;           // metres to it
    u32 points = 0;
    bool out = false;            // didn't finish in time
    size_t rider = 0;            // 0 for me, or 1 on for one of others_
  };
  // What each player at this window has of their own on their part of it, the first player's first.
  struct Seat {
    std::unique_ptr<online::Hud> hud;  // none if it can't be read
    float hudWidth = 640.0f;           // of their part, in the display's units
    std::vector<std::string> lines;    // what it was last told to say: some displays only hear of it with a step
    std::optional<size_t> watched;     // the rider whom they watch after their finish
    double watchedSince = 0.0;         // when that one was last seen riding, by the race's clock
    // In a freeride: when they were sent to `offTo` (Race::Clock), else less than 0; where they set off last, and which way.
    double backSince = -1.0;
    std::pair<online::Vec3, online::Vec3> offTo;
    std::unique_ptr<online::CourseMap> map;  // where the course has one
    double mapDue = 0.0;                     // steps of the map's
    int mapSteps = 0;                        // since it came up
  };
  std::shared_ptr<const online::CourseDetails> mapOf_;  // the seats' maps, which it has to outlive
  std::array<Seat, online::kMostPlayersHere> seats_;
  const online::Race* RaceOf(size_t rider) const { return rider ? others_[rider - 1].race.get() : race_.get(); }
  const online::ShownLeft& LeftOf(size_t rider) const { return rider ? others_[rider - 1].left : left_; }
  // With several players the results wait for all of them to be through, and then have the whole window.
  bool AllThrough() const;
  bool settled_ = false;    // that is a while ago: the first player's display goes on to them
  bool resultsUp_ = false;  // and has them up
  std::vector<Placed> Standings() const;
  std::string ResultOf(const Placed& m) const;
  online::ShownLeft left_;     // this player's, on the race display
  void StepShownLeft();
  // When the race is over for who is still in it, by the race's clock: a minute after the first finish.
  std::optional<double> EndsAt() const;  // the first first; of those who race against each other
  std::pair<online::Vec3, online::Vec3> StartOf(size_t place, size_t count) const;
  size_t guests_ = 0;  // how many of others_
  PadOwners padOwners_;
  online::Party* party_;
  // A party's race that is shown again: the view then has a party of its own, which only says what was heard then.
  std::shared_ptr<const online::Replay> replay_;
  std::unique_ptr<online::Party> playedParty_;
  size_t played_ = 0;        // of what was heard
  size_t ahead_ = 0;         // and of that for Other::ahead
  bool replayOver_ = false;  // what is kept has all been shown
  bool ownCamera_ = false;   // whoever watches the replay chose whom to look at: no longer as its player did
  bool Live() const { return party_ && !replay_; }
  // What the run that is ridden again right now had of a party; null for one that had none.
  const online::Ghost::InParty* PartyOfRun() const {
    const online::Ghost* const run = party_ ? nullptr : rehearsing_ ? &rival_->run : check_.get();
    return run && run->party ? &*run->party : nullptr;
  }
  void RewindTape();
  void PlayHeard();
  void EndReplay();
  void LookAt(size_t player, std::optional<size_t> whom);
  void NextCamera();
  // The race that is on, to be one.
  std::function<void(online::Replay)> keepReplay_;
  std::unique_ptr<online::Replay> taping_;
  size_t tapeSize_ = 0;      // bytes, about
  double tapeDone_ = -1.0;   // when everybody was through, by the race's clock
  void StartTape();
  void TapeHeard();
  void Tape(online::Tape::Heard heard);
  void TapeStep(const online::RideInput& input, u16 others);
  void TapeResults();
  void EndTape();
  online::EventRules rules_;
  std::optional<double> limit_;  // how long the event may last (Style::TimeLimit), with what checkpoints and the course gave
  online::Checkpoints checkpoints_;  // none without a limit
  std::vector<Other> others_;
  std::vector<const online::RiderState*> othersHeard_;  // the others, for the sounds
  bool announcerTalks_ = false, djTalks_ = false;  // as last logged
  std::vector<online::SoundMoment::Player> playersHeard_;  // likewise the guests
  std::vector<online::CameraView> ears_;                   // and where all players hear from
  std::map<std::pair<std::string, std::string>, online::Character> otherCharacters_;  // by who and in what; the loader's
  bool held_ = false, heldStill_ = false;
  bool waiting_ = false;   // for the others, once ready
  bool readying_ = false;
  int drawn_ = 0;          // pictures, while readying
  int calm_ = 0;           // those of them in a row, up to the last, that took no longer than they should
  bool settles_ = true;    // the course has just been loaded, or a party's next race is coming: all takes its time to be ready
  double shownFor_ = 0.0, readiedFor_ = 0.0;            // seconds: the loading screen, and since the riders were put at the start
  std::optional<online::CameraView> around_;            // where the course is drawn from behind the loading screen
  std::vector<online::RiderSetup> setups_;  // of the race
  double startedAt_ = 0.0;  // the party's clock at the first step
  double settling_ = 0.0;   // seconds until the first step, without a party
  u32 place_ = 0;           // this player's at the start of a party's race
  online::CourseRenderer renderer_;
  online::FreeCamera camera_;
  double time_ = 0.0;  // the course's, from when it first showed
  std::unique_ptr<online::CameraView> fixedView_;
  std::optional<std::pair<online::Vec3, online::Vec3>> from_;  // where to set off, and which way, in place of the course's start

  // The loader's until `loaded_`, then the view's.
  online::Course course_;
  std::string courseName_, myName_;  // this player's, as the results have them
  std::string calledHere_;            // what the player calls their character, if they made them
  online::Ground ground_;
  online::Character character_;
  bool hasCharacter_ = false;
  std::string error_;
  bool ok_ = false;
  std::atomic<bool> loaded_{false};
  std::atomic<int> part_{0};  // of kLoadParts, the one it is at
  std::thread loader_;

  std::vector<i32> figures_;              // the rider's, in the renderer, from the finest down; none for the plain one
  std::vector<i32> AddFigures(const online::Character& character);
  Look look_;
  std::unique_ptr<LoadingView> loading_;
  float dt_ = 0.0f;  // of this frame
  online::CourseRoute route_;
  online::Vec3 start_, startDirection_;
  std::vector<online::Course::Start> starts_;
  bool startsAhead_ = false;  // Course::startsAhead
  std::shared_ptr<const online::Moves> moves_;
  std::unique_ptr<online::Race> race_;        // none on a course without a route
  std::unique_ptr<online::RouteFollower> line_;  // for a script that steers along the course
  online::Vec3 followedFrom_;                    // where it was a while ago, to see that it is stuck
  double best_ = 0.0;                         // the best time on the course, in seconds; 0 for none
  double toBeat_ = 0.0;                       // and the one to beat in this time challenge, which stays when it is beaten
  online::Records* records_ = nullptr;
  bool bestNow_ = false;                      // and whether this race beat an earlier one
  std::optional<NewBest> newBest_;
  bool counted_ = false;                      // it began with a countdown
  bool again_ = false;                        // asked to race again
  bool quiet_ = false;
  std::unique_ptr<online::CourseLife> life_;  // of another game's course than the one that is played
  std::unique_ptr<online::Riders> riders_;  // this player, then the others; none if there is nothing to ride on
  const online::RiderState& Me() const { return riders_->State(0); }
  online::RiderState before_, shown_;     // at the last step but one, and as drawn
  online::ThingsNow thingsBefore_;  // and its things then
  online::ThingsNow thingsShown_;   // and between that and now, for the picture
  double stepsDue_ = 0.0;
  online::Pace pace_;
  double clockSeen_ = 0.0, clockShown_ = 0.0;  // a party's, as last read and as pictures go by it
  i32 steps_ = 0;
  std::vector<Held> script_;
  // This player's run so far, step by step; none where it can't be ridden again by what they held alone.
  std::unique_ptr<online::Ghost> run_;
  void FinishRun(double time, u32 points);  // has it whole; the records may keep it
  // An earlier run that is seen beside this one. It is ridden again before the race, by all that a race has, with nobody
  // seeing or hearing it, and how its rider moved is kept; the race then finds the course as it always is. So the ghost can't
  // touch anybody or anything.
  // A replay beside its run, and when by the race's clock it began to be otherwise.
  struct Compared {
    online::GhostCheck check;
    double at = 0.0, othersAt = 0.0;
  };
  void Compare(const online::Ghost& run, Compared& to, u16 others) const;
  // Only with --log-details: players aren't told, as that would help to make runs up.
  void LogWhyOtherwise(const online::Ghost& run, const Compared& it) const;
  struct Rival {
    online::Ghost run;
    std::vector<Other> others;  // of its race
    online::Party* party = nullptr;  // that of the race it is beside, while it is ridden: the run had none
    std::shared_ptr<const online::Moves> moves;
    std::vector<i32> figures;
    float apart = 0.0f;                      // m: the furthest from where the run was
    std::optional<double> partedAt;          // by the race's clock, when that got to be more than a little
    std::optional<std::pair<double, u32>> finish;  // time and points
    Compared compared;
    bool ridden = false;
    bool old = false;                        // it can't be ridden the same way any more, and was led along where it was
    double took = 0.0;                       // seconds
    online::GhostTrack track;
    // After each step, how far it still had to go, in metres, and its points; no points if they aren't known.
    std::vector<float> left;
    std::vector<u32> points;
    float nameSeen = 1.0f;
  };
  std::unique_ptr<Rival> rival_;
  // This run as it goes on, to be the next race's ghost if it is the best (`ridden`, once that is known).
  std::unique_ptr<Rival> coming_;
  std::string ghostFolder_;
  bool raceBest_ = false, keepsRaces_ = false;
  bool rehearsing_ = false;
  void KeepRace(const std::string& path) const;
  void KeepGhost(const online::BestRun& run, const std::vector<online::BestRun>& before);  // of the records, which have it now
  struct Gap {
    std::string text;
    bool ahead = false;
    std::optional<double> seconds;  // behind it, for a time
  };
  double NowToBeat() const;  // in a time challenge that player 1 is still riding: the time to beat, 0 for none
  Gap ToRival() const;  // nothing to say: empty
  void SwapRival();  // the race's riders and rules for those of the ghost's, and back
  void Rehearse();   // some of it
  std::optional<online::RiderState> RivalNow() const;  // where it is in this picture; nothing without one, or once it is through
  float RivalSeen(const online::RiderState& ghost) const;
  void ShowRival(std::vector<online::CourseFigure>& figures) const;
  std::string ghostTo_;
  std::unique_ptr<online::Ghost> check_;
  float checkApart_ = 0.0f;  // m: the furthest so far
  Compared checked_;
  online::RideVersions riding_;
  bool led_ = false;         // `by` in Ride goes from here on where the run was, as it rides otherwise by itself
  void Lead(const online::Ghost& run);
  void SeeLed(const online::Ghost& run);
  void LogLed() const;
  std::unique_ptr<WireCheck> wire_;
  struct { double sum = 0.0; float most = 0.0f; int steps = 0, far = 0; } ledOff_;  // m from the run while led; steps more than a metre
  bool spectates_ = false;
  std::optional<double> doneAt_;  // since when everybody in a party's race is through, by its clock
  bool watching_ = false;    // `check_` is shown at its own pace
  bool validating_ = false;
  std::optional<Verdict> verdict_;
  bool StepByStep() const;
  bool Settles() const { return settles_ && !StepByStep() && !validating_; }
  std::optional<online::CameraView> LookAround() const;
  bool LeftAndRight() const { return Players() > 2 || (Players() == 2 && look_.sideBySide); }  // the players' parts of the window
  bool flying_ = false;  // a course that nobody rides on: the camera goes anywhere
  static constexpr int kSoundRate = 48000;
  audio::Stage stage_{kSoundRate};
  std::vector<Image> pictures_;  // of what riders throw up, until the renderer has them
  std::unique_ptr<online::RideSounds> sounds_;  // the loader's first; none if they can't be read
  std::vector<std::unique_ptr<online::RiderVoices>> voices_;  // likewise, of the riders of other games
  std::unique_ptr<online::CourseSounds> courseSounds_;  // likewise, of another game's course; none if it has nothing to be heard
  std::string recordTo_;
  std::vector<i16> recorded_;
  double recordDue_ = 0.0;                      // frames
  bool heard_ = false;
  std::unique_ptr<platform::AudioOutput> output_;  // closed before the stage goes

  std::vector<render::CanvasImage> hudImages_, mapImages_;
  render::ButtonImages* buttons_ = nullptr;
  std::vector<online::HudQuad> hudQuads_;
  std::vector<i32> hudSounds_, hudSoundsHeard_;  // those of the display in hand, and of the step so far
  bool musicHeard_ = false;

  State state_ = State::Loading;
  void AskToLeave();
  double leavePressed_ = -1e9;
  bool leave_ = false, leaveAsked_ = false, menu_ = false, lobby_ = false, quit_ = false, paused_ = false;
  size_t menuPlayer_ = 0;  // who asked for the menu
  std::array<bool, static_cast<size_t>(platform::Key::Count)> keys_{};
  std::vector<Pad> pads_;
  bool looking_ = false;  // the mouse button is held
  Vec2 mouse_;
  Vec2 mouseMoved_;       // since the last update, in pixels
};

}  // namespace ssx::app
