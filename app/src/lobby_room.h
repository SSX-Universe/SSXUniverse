#pragma once

#include "ssx/audio/stage.h"
#include "ssx/launcher/event_lobby_screen.h"
#include "ssx/online/content.h"
#include "ssx/online/course_renderer.h"
#include "ssx/platform/audio.h"
#include "ssx/platform/event.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace ssx::app {

// An online party standing together, dressed as they are, behind their lobby. Where they stand is their game's waiting
// room (online::Content::LoadWaitingRoom). Everything loads on a thread of its own, one after the other; who isn't
// there yet, or can't be shown on this machine, has only their name.
class LobbyRoom {
public:
  struct Member {
    u32 id = 0;
    std::string characterId, outfit;
    bool me = false;
  };
  // The content of a game by its id; null for one that isn't installed.
  using MakeContent = std::function<std::unique_ptr<online::Content>(const std::string& gameId)>;

  // `games`: whose waiting room it is, the first of them that has one.
  LobbyRoom(rhi::Device& device, std::vector<std::string> games, MakeContent makeContent);
  ~LobbyRoom();  // waits for what is still loading
  LobbyRoom(const LobbyRoom&) = delete;
  LobbyRoom& operator=(const LobbyRoom&) = delete;

  const std::vector<std::string>& Games() const { return games_; }
  // The course that was chosen, by its content id: what is seen outside of the room is as it is there, if the game can.
  // `picture`: a file (TGA) for a room that has a screen for it; may be empty.
  void SetCourse(const std::string& courseId, const std::string& picture) { courseId_ = courseId, coursePicture_ = picture; }
  // The outfits there are for them changed: contents are made anew before anybody else is read.
  void Renew() { renew_ = true; }
  // Who is there now, in the order they came.
  void Update(const std::vector<Member>& members, float dt);
  // The camera goes round the room by dragging with the right mouse button, or with the right stick of any controller.
  // `width`: of the window, in the events' units. Without `usable` nothing new begins, such as under another screen.
  void OnEvent(const platform::Event& e, float width, bool usable);
  void Turn(float turn, float tilt);  // radians: round it as yaw goes, and up over it
  // How large the menus are drawn, 1 as usual.
  void SetUiScale(float scale) { uiScale_ = scale; }
  // How loud the room is, 0 to 1; silent until this is called.
  void SetVolume(float volume);
  // What the launcher's screen has to know for a picture this large: where everybody's head is, in the order of
  // Update's list. Not shown until the room is there.
  launcher::LobbyScene Scene(Vec2 size) const;
  // Draws the backbuffer's `area`, in passes of its own, once the scene is shown.
  void Draw(rhi::CommandList& cl, const Rect& area, float dt);

private:
  using Look = std::pair<std::string, std::string>;  // who, and in what
  struct Person {
    Member member;
    bool placed = false;
    i32 way = -1;      // of online::Standing::Ways; -1 stands at a place of the room's
    size_t place = 0;  // which, then
    online::Vec3 at, head;
    float facing = 0.0f;
    Look shown;  // of `standing`
    i32 figure = -1;
    std::shared_ptr<const online::Figure> kept;  // to be put in the renderer again
    std::unique_ptr<online::Standing> standing;
    bool failed = false;  // with `tried`
    Look tried;
  };
  online::Content* ContentOf(const std::string& characterId);
  void LoadNext();
  void TakeLoaded();
  void NoRoom(const std::string& why);  // of the game that was tried: on to the next one
  void AddFigure(Person& person);
  bool Refresh();  // gives the renderer the room and who is still in it, and nothing else
  void FindPlace(Person& person);
  online::Standing::Way Takes(const Person& person) const;
  void Ride(float dt);
  float Swing() const { return swing_ * swingLeft_ * swingLeft_ * (3.0f - 2.0f * swingLeft_); }
  online::Placement Stands(const Person& person) const;  // where they are now
  void HideWalls(const online::CameraView& view, float dt);
  online::CameraView Camera(Vec2 size) const;

  rhi::Device& device_;
  std::vector<std::string> games_;
  size_t game_ = 0;  // of those
  MakeContent makeContent_;
  std::map<std::string, std::unique_ptr<online::Content>> contents_;
  online::CourseRenderer renderer_;
  online::WaitingRoom room_;
  bool ready_ = false, failed_ = false, renew_ = false;
  std::string courseId_, shownCourse_, loadingCourse_;  // chosen, what the room was read for, and is read for now
  std::string coursePicture_, loadingPicture_;
  std::string thrownGame_;  // whose pictures for RiderSpray the renderer has
  std::vector<Image> thrown_;
  int figures_ = 0;  // in the renderer, also of those who changed since
  std::vector<Person> people_;
  double time_ = 0.0;
  float turn_ = 0.0f, tilt_ = 0.0f;  // of the camera, from the room's own
  // From where a room looked another way until the course changed, everybody and the camera turn to its new one together:
  // radians it began with, and how much of the way is left, 1 to 0.
  float swing_ = 0.0f, swingLeft_ = 0.0f;
  bool turned_ = false;              // since the last frame
  bool dragging_ = false;
  Vec2 mouse_;
  std::map<u32, Vec2> sticks_;  // of each controller
  struct Wall {
    bool away = false;
    float strength = 1.0f;
  };
  std::vector<Wall> walls_;  // of the room's
  float uiScale_ = 1.0f;

  static constexpr int kSoundRate = 48000;
  double rode_ = 0.0;  // seconds since the room was there
  audio::Stage stage_{kSoundRate};
  std::unique_ptr<platform::AudioOutput> output_;  // closed before the stage goes
  std::vector<audio::Stage::Id> heard_;            // of the ride's sounds, as they play

  // The loader's until `loaded_`.
  std::thread loader_;
  std::atomic<bool> loaded_{false};
  bool loadsRoom_ = false;
  Look loading_;
  std::string error_;
  online::WaitingRoom nextRoom_;
  online::Character nextCharacter_;
  std::unique_ptr<online::Standing> nextStanding_;
};

}  // namespace ssx::app
