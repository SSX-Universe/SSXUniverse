#include "ssx/online/chat.h"
#include "ssx/online/party.h"
#include "ssx/online/replay.h"

#include "fake_network.h"
#include "running.h"
#include "ssx/core/sha1.h"
#include "ssx/net/wire.h"
#include "ssx/online/content_id.h"
#include "ssx/online/ssx/content.h"
#include "ssx/online/ssx/style.h"
#include "ssx/online/ssx3/content.h"
#include "ssx/online/ssx3/style.h"
#include "ssx/online/tricky/content.h"
#include "ssx/online/tricky/style.h"
#include "test_framework.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>

using namespace ssx;
using namespace ssx::online;
using test::FakeNetwork;
using test::FakeTransport;

namespace {

Placement Turned(float yaw, float pitch, Vec3 at, float size = 1.0f) {
  const float c = std::cos(yaw), s = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
  const Vec3 y{-s * cp, c * cp, sp}, x{c, s, 0};
  return {x * size, y * size, Cross(x, y) * size, at};
}

RiderState SomeRider(float along, float yaw) {
  RiderState r;
  r.board = Turned(yaw, 0.3f, {along, 2, 3});
  for (int i = 0; i < 27; ++i) {
    const float n = static_cast<float>(i);
    r.bones.push_back(Turned(yaw + n * 0.7f, n * 1.3f, r.board.offset + Vec3{0.1f * n, -0.3f, 1.0f}, 0.94f));
  }
  r.bones[3].z = r.bones[3].z * -1.0f;  // a mirrored one
  r.shapes = {0.0f, 0.5f, 1.0f};
  r.velocity = {20, -3, 1};
  r.sun = 0.5f;
  r.onRail = true;
  return r;
}

bool Close(Vec3 a, Vec3 b, float within) { return Length(a - b) < within; }
bool Close(const Placement& a, const Placement& b) {
  return Close(a.x, b.x, 3e-4f) && Close(a.y, b.y, 3e-4f) && Close(a.z, b.z, 3e-4f) && Close(a.offset, b.offset, 1e-3f);
}

// A party on a bad network, with clocks that have nothing to do with each other.
struct Together {
  FakeNetwork net;
  std::vector<std::unique_ptr<Party>> all;
  std::vector<double> ahead{100.0, 1234.5, 23.0};

  explicit Together(size_t count, u32 ip = 1) {
    ahead.resize(std::max(ahead.size(), count), 55.0);
    net.delay = 0.04, net.jitter = 0.03, net.lossPercent = 10, net.doublePercent = 5;
    all.push_back(Party::Host(std::make_unique<FakeTransport>(net, u16{100}, ip), "Host", "v1"));
    for (size_t i = 1; i < count; ++i) {
      all.push_back(Party::Join(std::make_unique<FakeTransport>(net, static_cast<u16>(100 + i), ip), {ip, 100}, "Guest", "v1"));
    }
  }
  template <class Each>
  void Run(double seconds, Each&& each) {
    for (const double end = net.now + seconds; net.now < end; net.now += 1.0 / 60.0) {
      for (size_t i = 0; i < all.size(); ++i) all[i]->Update(net.now + ahead[i]);
      for (size_t i = 0; i < all.size(); ++i) each(i, *all[i]);
    }
  }
  void Run(double seconds) {
    Run(seconds, [](size_t, Party&) {});
  }
};

}  // namespace

SSX_TEST(RidersSurviveTheWire) {
  RiderState sent = SomeRider(-1441.25f, 2.0f);
  sent.doing = 0x2A5F1234;
  sent.flight = {.since = 0.25f, .turnedAt = {-1440, 1, 2}, .landsIn = 1.5f, .landsAt = {-1400, 5, -20}};
  std::vector<u8> bytes;
  // With what the bones keep their places on, which is found by watching, they take less than half.
  {
    RiderTeller teller;
    RemoteRider there;
    std::vector<u8> data;
    float off = 0.0f;
    for (int i = 0; i < 200; ++i) {
      RiderState moving = sent;
      const float bend = std::sin(static_cast<float>(i) * 0.2f);
      moving.bones[0] = Turned(static_cast<float>(i) * 0.05f, 0.2f, sent.board.offset + Vec3{0, 0, 1}, 0.94f);
      for (size_t n = 1; n < moving.bones.size(); ++n) {
        const Placement& on = moving.bones[n - 1];
        moving.bones[n] = Turned(bend + static_cast<float>(n), bend * 0.4f, on.Point({0.05f, 0.02f, 0.03f}), 0.94f);
      }
      const double clock = static_cast<double>(i) * 0.06;
      CHECK(teller.Due(moving, clock));
      if (const BoneLinks* links = teller.NewLinks()) {
        std::vector<u8> told;
        WriteLinks(*links, told);
        CHECK(there.AddLinks(told));
        for (size_t cut = 0; cut < told.size(); ++cut) CHECK(!there.AddLinks(std::span(told).first(cut)));
      }
      data.clear();
      teller.Write(moving, data, false);
      RiderState read;
      CHECK(there.Add(clock, clock, data));
      if (const RiderState* s = there.At(clock); s && i > 100) off = std::max(off, Length(s->board.offset - moving.board.offset));
      if (i > 100) CHECK(data.size() < 240 && !ReadRider(data, read));  // which can't be read without them
    }
    CHECK(off < 0.05f);
  }
  WriteRider(sent, bytes);
  CHECK(bytes.size() < 500);
  RiderState got;
  CHECK(ReadRider(bytes, got));
  CHECK(got.bones.size() == sent.bones.size() && got.shapes.size() == 3 && got.onRail && !got.inAir);
  CHECK(Close(got.board, sent.board) && Close(got.velocity, sent.velocity, 0.02f));
  CHECK(std::abs(got.shapes[1] - 0.5f) < 0.01f && got.doing == sent.doing);
  CHECK(Close(got.flight.turnedAt, sent.flight.turnedAt, 1e-3f) && Close(got.flight.landsAt, sent.flight.landsAt, 1e-3f));
  CHECK(std::abs(got.flight.since - 0.25f) < 0.001f && std::abs(got.flight.landsIn - 1.5f) < 0.001f);
  bool same = true;
  for (size_t i = 0; i < sent.bones.size(); ++i) same = same && Close(got.bones[i], sent.bones[i]);
  CHECK(same);

  // Any other bytes are refused or give a sound rider.
  std::mt19937 random(5);
  bool sound = true;
  for (int i = 0; i < 4000; ++i) {
    std::vector<u8> bad = bytes;
    if (i % 2) bad.resize(random() % bad.size());
    for (int n = 0; n < 4 && !bad.empty(); ++n) bad[random() % bad.size()] = static_cast<u8>(random());
    RiderState r;
    if (!ReadRider(bad, r)) continue;
    for (const Placement& b : r.bones) sound = sound && std::isfinite(Length(b.x) + Length(b.y) + Length(b.z) + Length(b.offset));
  }
  CHECK(sound);
}

SSX_TEST(RemoteRidersMoveSmoothly) {
 for (const double away : {0.05, 0.215}) {  // s: next door, and through a server on another continent
  RemoteRider r;
  CHECK(r.At(0.0) == nullptr);
  std::mt19937 random(3);
  struct Flying {
    double arrives, clock;
  };
  std::vector<Flying> flying;
  for (double t = 0.0; t < 20.0; t += 0.05) {
    if (random() % 10 != 0) flying.push_back({t + away + static_cast<double>(random() % 30) / 1000.0, t});
  }
  float before = 0.0f, worst = 0.0f, furthest = 0.0f, apart = 0.0f;
  double delay = 0.0;  // while they are raced against
  size_t next = 0;
  for (double now = 0.0; now < 19.5; now += 1.0 / 60.0) {
    for (; next < flying.size() && flying[next].arrives <= now; ++next) {
      RiderState s;
      s.board.offset = {static_cast<float>(flying[next].clock * 20.0), 0, 0};
      s.velocity = {20, 0, 0};
      s.shapes = {static_cast<float>(flying[next].clock)};  // how they stand: by this one can tell when
      r.Add(flying[next].clock, now, std::move(s));
    }
    const RiderState* s = r.At(now, nullptr, now > 9.5);  // from then on they are only watched
    if (!s) continue;
    if (now > 2.0) worst = std::max(worst, std::abs(s->board.offset.x - before - 20.0f / 60.0f));
    before = s->board.offset.x;
    if (now < 9.5) delay = r.Delay();
    if (now > 14.0) apart = std::max(apart, std::abs(s->shapes[0] - before / 20.0f));
    if (now > 2.0 && now < 9.5) furthest = std::max(furthest, static_cast<float>(now * 20.0) - before);
  }
  CHECK(worst < 0.07f);  // a third of a metre a frame, give or take
  CHECK(apart < 0.002f);  // s: they stand as they did where they are shown
  CHECK(delay > away + 0.03 && delay < away + 0.2);
  CHECK(furthest < (away < 0.1 ? 0.2f : 4.0f));  // who is near is where they are, who is far a little behind
 }
}

// The host's clock as a guest knows it is put right gradually, never by a jump: a race is stepped by it, so a jump would
// throw the guest's own rider, and the others, forward or back.
SSX_TEST(PartyClocksDontJump) {
  Together t(2);
  t.net.jitter = 0.12;  // each answer about the time is off by up to 60 ms another way
  t.Run(3.0);
  Party &host = *t.all[0], &guest = *t.all[1];
  host.SetEvent({"game", "game/course/one"});
  host.SetMine("game/rider/x", "", true, true);
  guest.SetMine("game/rider/y", "", true, true);
  t.Run(1.0);
  host.Start();
  t.Run(0.5);
  host.Loaded(1.0);
  guest.Loaded(1.0);
  t.Run(1.0);
  CHECK(guest.Clock().has_value());
  double before = guest.Clock().value_or(0.0), most = 0.0;
  t.Run(30.0, [&](size_t i, Party& p) {
    if (i != 1 || !p.Clock()) return;
    most = std::max(most, std::abs(*p.Clock() - before - 1.0 / 60.0));
    before = *p.Clock();
  });
  CHECK(most < 0.002);  // a twentieth of a frame
  CHECK(std::abs(*guest.Clock() - *host.Clock()) < 0.05);
}

// What test runs put on a connection: held back, in another order, and some lost.
SSX_TEST(TroubledConnectionsHoldPacketsBack) {
  static double now = 0.0;
  FakeNetwork net;
  auto troubled = net::MakeTroubledTransport(std::make_unique<FakeTransport>(net, u16{1}), {.delay = 0.1, .jitter = 0.05, .loss = 0.2}, [] { return now; });
  FakeTransport other(net, u16{2});
  const u8 packet[] = {1, 2, 3};
  for (int i = 0; i < 1000; ++i) troubled->Send({1, 2}, packet);
  platform::NetAddress from;
  std::vector<u8> got;
  now = 0.099;
  CHECK(!troubled->Receive(from, got));  // what is held goes on being sent or received
  CHECK(!other.Receive(from, got));
  now = 0.125;
  (void)troubled->Receive(from, got);
  int early = 0, all = 0;
  while (other.Receive(from, got)) ++early;
  now = 0.151;
  (void)troubled->Receive(from, got);
  for (all = early; other.Receive(from, got); ++all) CHECK(got.size() == 3);
  CHECK(early > 250 && early < 550);  // about half of them by half the jitter
  CHECK(all > 740 && all < 860);      // a fifth lost
}

SSX_TEST(PartiesChooseStartAndRaceTogether) {
  Together t(3);
  t.Run(3.0);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2];
  CHECK(host.GetStage() == Party::Stage::Lobby && host.Members().size() == 3);
  CHECK(a.GetStage() == Party::Stage::Lobby && a.Members().size() == 3 && b.Members().size() == 3);
  host.SetEvent({"game", "game/course/one"});
  host.SetMine("game/rider/x", "", false, true);
  a.SetMine("game/rider/y", "+12-7", false, true);
  b.SetMine("other/rider/z", "", false, false);
  t.Run(1.0);
  CHECK(a.Event().courseId == "game/course/one" && host.Find(a.Me())->characterId == "game/rider/y");
  CHECK(host.Find(a.Me())->outfit == "+12-7" && a.Find(b.Me())->outfit.empty());
  CHECK(a.Find(b.Me())->characterId == "other/rider/z");
  a.SetMine("game/rider/y", "", true, true);
  b.SetMine("other/rider/z", "", true, false);
  t.Run(1.0);
  CHECK(!host.CanStart());  // one of them hasn't what it takes
  b.SetMine("other/rider/z", "", true, true);
  t.Run(1.0);
  CHECK(host.CanStart());
  // How the host keeps the room reaches the others, and says nothing about who is ready.
  host.SetRoom({.most = 2, .open = false, .toFinish = 90});
  a.SetRoom({.most = 5});  // isn't the host
  t.Run(1.0);
  CHECK(host.CanStart() && a.Members().size() == 3 && b.Room() == PartyRoom({.most = 2, .open = false, .toFinish = 90}) && a.Room() == b.Room());
  const auto late = Party::Join(std::make_unique<FakeTransport>(t.net, u16{109}), {1, 100}, "Late", "v1");
  t.Run(3.0, [&](size_t i, Party&) { if (i == 0) late->Update(t.net.now); });
  CHECK(late->GetStage() == Party::Stage::Closed && host.Members().size() == 3);
  host.SetRoom({});
  host.SetEvent({"game", "game/course/two"});
  CHECK(!host.CanStart());  // they were ready for something else
  t.Run(1.0);
  CHECK(!a.Find(a.Me())->ready);
  a.SetMine("game/rider/y", "", true, true);
  b.SetMine("other/rider/z", "", true, true);
  t.Run(1.0);
  host.Start();
  t.Run(0.5);
  CHECK(a.GetStage() == Party::Stage::Loading && a.Racing() && b.Racing() && a.Round() == host.Round());
  CHECK(a.Seed() == host.Seed() && b.Seed() == host.Seed());
  host.Loaded(3.0);
  a.Loaded(4.5);
  t.Run(1.0);
  CHECK(!host.Clock());  // b isn't there yet
  b.Loaded(3.0);
  t.Run(1.0);
  CHECK(host.GetStage() == Party::Stage::Racing && a.Clock() && b.Clock());
  CHECK(*host.Clock() < -2.0);  // long enough for who waits longest
  CHECK(std::abs(*a.Clock() - *host.Clock()) < 0.03 && std::abs(*b.Clock() - *host.Clock()) < 0.03);  // whatever their own clocks say

  // Everybody goes their own speed; each sees the others where they were a moment ago.
  t.Run(8.0, [](size_t i, Party& p) {
    const double clock = *p.Clock(), speed = 10.0 + static_cast<double>(i);
    RiderState rider = SomeRider(static_cast<float>(std::max(clock, 0.0) * speed), 0.0f);
    rider.velocity = {clock < 0.0 ? 0.0f : static_cast<float>(speed), 0, 0};
    p.SendRider(rider, clock, 1000.0f - static_cast<float>(i) * 10.0f);
  });
  const RiderState* seen = a.RiderOf(b.Me());
  CHECK(seen != nullptr && seen->bones.size() == 27);
  CHECK(seen && std::abs(seen->board.offset.x - static_cast<float>(*a.Clock() * 12.0)) < 1.0f);  // carried on to where they are by now
  // Two steps that are made at once each have them where they were at that step, not twice at the same place.
  const double clock = *a.Clock();
  const float first = a.RiderOf(b.Me(), nullptr, clock + 1.0 / 60.0)->board.offset.x, second = a.RiderOf(b.Me(), nullptr, clock + 2.0 / 60.0)->board.offset.x;
  CHECK(second - first > 0.1f && second - first < 0.3f);  // 0.2 m a step
  CHECK(a.Standings()[0]->id == b.Me() && a.Standings()[2]->id == host.Me());
  // A blow reaches the one it hit, once, and nobody else.
  const u8 blow[] = {1, 2, 3};
  a.SendBlow(b.Me(), blow);
  a.SendBlow(b.Me(), std::vector<u8>(1000));
  t.Run(1.0);
  const auto taken = b.TakeBlows();
  CHECK(taken.size() == 1 && taken[0].from == a.Me() && taken[0].what == std::vector<u8>({1, 2, 3}));
  CHECK(b.TakeBlows().empty() && host.TakeBlows().empty() && a.TakeBlows().empty());
  a.Finish(61.234, 4200);
  t.Run(0.5);
  CHECK(host.Standings()[0]->id == a.Me() && host.Standings()[0]->time && std::abs(*host.Standings()[0]->time - 61.234) < 1e-9);
  CHECK(host.Standings()[0]->points == 4200);
  // The others have a minute from then, by the race's clock, and are out after it.
  CHECK(host.EndsAt() && b.EndsAt() && std::abs(*host.EndsAt() - (61.234 + Party::kToFinish)) < 1e-6);
  CHECK(!host.AllDone() && !host.Out(*host.Find(b.Me())));
  // A time limit (Style::TimeLimit) that is over puts them out sooner; none, and it is the minute again.
  host.SetTimeLimit(*host.Clock() - 0.1);
  CHECK(host.Out(*host.Find(b.Me())) && !host.Out(*host.Find(a.Me())));
  host.SetTimeLimit(std::nullopt);
  CHECK(!host.Out(*host.Find(b.Me())));
  t.Run(*host.EndsAt() - *host.Clock() + 0.5);
  CHECK(host.Out(*host.Find(b.Me())) && host.Out(*host.Find(host.Me())) && !host.Out(*host.Find(a.Me())) && host.AllDone() && b.AllDone());

  // One goes back to the lobby, then the host ends it for all and starts again.
  b.LeaveRace();
  t.Run(0.5);
  CHECK(b.GetStage() == Party::Stage::Lobby && a.GetStage() == Party::Stage::Racing);
  CHECK(!a.Find(b.Me())->here && a.RiderOf(b.Me()) == nullptr);
  CHECK(!a.Find(b.Me())->Counts() && a.Standings()[2]->id == b.Me());
  // Who finished keeps their result when they leave.
  a.LeaveRace();
  t.Run(0.5);
  CHECK(!host.Find(a.Me())->here && host.Find(a.Me())->Counts() && host.Standings()[0]->id == a.Me() && host.Standings()[0]->time);
  host.LeaveRace();
  t.Run(0.5);
  CHECK(a.GetStage() == Party::Stage::Lobby);
  host.Start();
  t.Run(0.5);
  CHECK(a.Racing() && b.Racing() && !a.Find(a.Me())->time);

  t.all.pop_back();  // b leaves
  t.Run(1.0);
  CHECK(host.Members().size() == 2 && host.Standings().size() == 3);  // who raced stays in the results
  t.all.erase(t.all.begin());  // and the host
  t.ahead.erase(t.ahead.begin());
  t.Run(net::Session::kSilenceTimeout + 2.0);
  CHECK(t.all[0]->GetStage() == Party::Stage::Closed && !t.all[0]->WhyClosed().empty());
}

// The host starts without who isn't ready or can't play; then the winner chooses what is next, or all of them vote.
SSX_TEST(PartiesChooseWhatIsNext) {
  Together t(4);
  t.Run(3.0);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2], &c = *t.all[3];
  const auto any = [](const PartyPick&) { return true; };
  host.SetRoom({.most = 16, .nextPlay = NextPick::Winner, .nextCourse = NextPick::Winner, .name = "Friday"});
  host.SetEvent({"game", "game/course/one"});
  host.SetMine("game/rider/x", "", false, true);
  a.SetMine("game/rider/y", "", true, true);
  b.SetMine("game/rider/y", "", false, true);
  c.SetMine("game/rider/y", "", false, false);
  t.Run(1.0);
  CHECK(a.Room() == host.Room() && a.Room().name == "Friday");
  CHECK(host.Picker(NextPick::Winner) == host.Me() && a.Picker(NextPick::Winner) == host.Me());  // nobody has won yet
  CHECK(!host.CanStart() && host.CanStart(Party::Who::Able));
  host.Start();
  CHECK(host.GetStage() == Party::Stage::Lobby);
  host.Start(Party::Who::Able);
  t.Run(1.0);
  CHECK(a.Racing() && b.Racing() && !c.Racing() && c.RaceOn());
  for (Party* p : {&host, &a, &b}) p->Loaded(1.0);
  t.Run(3.0);
  b.Finish(50.0, 0);
  t.Run(0.5);
  a.Finish(51.0, 0);
  host.Finish(52.0, 0);
  t.Run(0.5);
  host.LeaveRace();
  t.Run(1.0);
  for (const Party* p : {&host, &a, &b, &c}) CHECK(p->Picker(NextPick::Winner) == b.Me() && p->Turn() == 1);
  const PartyPick two{"game", "game/course/two"}, three{"game", "game/course/three", EventKind::Slopestyle};
  a.SetPick(a.Turn(), three);  // not theirs to say
  b.SetPick(b.Turn(), two);
  b.SetPick(0, three);  // of the turn before
  t.Run(1.0);
  CHECK(host.Next(any) == two && !host.Next([](const PartyPick&) { return false; }));
  // By vote, the game apart from the course: the most, or one lot of all the votes.
  host.SetRoom({.nextPlay = NextPick::Vote, .nextCourse = NextPick::Vote});
  host.SetEvent({"game", "game/course/three"});
  t.Run(1.0);
  CHECK(c.Picker(c.Room().nextCourse) == net::kNobody && !host.Next(any));
  CHECK(host.CountVotes(any, 1).plays.Won()->id == "game");
  std::set<std::string> drawn;
  for (int left = 1; left <= 20; ++left) {  // "two" by b against "three" by a: either
    const PartyVote came = host.CountVotes(any, static_cast<u32>(left));
    const PartyVote::Choice* won = came.courses.Won();
    CHECK(won && won->votes == 1);
    drawn.insert(won->id);
  }
  CHECK(drawn == (std::set<std::string>{two.courseId, three.courseId}));
  a.SetPick(a.Turn(), {"other", three.courseId, three.kind});
  c.SetPick(c.Turn(), {"", kAnyPick});
  host.SetPick(host.Turn(), {"game", kAnyPick});
  for (Party* p : {&host, &a, &b}) p->SetPlays({"game", "other"});
  t.Run(1.0);
  PartyVote vote = host.CountVotes(any, 7);
  CHECK(vote.courses.Won()->id == kAnyPick && vote.courses.Won()->votes == 2 && vote.courses.choices.size() == 3);
  CHECK(vote.plays.Won()->id == "game" && vote.plays.Won()->votes == 2);  // c has none
  // Any of one game's counts only where everybody has that game.
  host.SetPick(host.Turn(), {"game", "game/*"}), c.SetPick(c.Turn(), {"", "third/*"});
  t.Run(1.0);
  vote = host.CountVotes([](const PartyPick&) { return false; }, 7);
  CHECK(vote.courses.choices.size() == 1 && vote.courses.Won()->id == "game/*");
  host.SetPick(host.Turn(), {"game", kAnyPick}), c.SetPick(c.Turn(), {"", kAnyPick});
  t.Run(1.0);
  // Or one of the two alone, where the other one is the host's, or the winner's.
  host.SetRoom({.nextCourse = NextPick::Vote});
  t.Run(0.5);
  CHECK(c.Room().VotesCourse() && !c.Room().VotesPlay());
  CHECK(host.CountVotes(any, 7).plays.choices.empty() && !host.CountVotes(any, 7).courses.choices.empty() && !host.Next(any));
  host.SetRoom({.nextPlay = NextPick::Winner, .nextCourse = NextPick::Vote}), b.SetPick(b.Turn(), {"other", two.courseId});
  t.Run(0.5);
  CHECK(host.Next(any) == (PartyPick{"other", ""}));
  host.SetRoom({.nextPlay = NextPick::Vote, .nextCourse = NextPick::Host}), b.SetPick(b.Turn(), two);
  t.Run(0.5);
  CHECK(host.CountVotes(any, 7).courses.choices.empty() && host.CountVotes(any, 7).plays.Won()->id == "game");
  // Drawn, what fewer voted for can win as well.
  host.SetRoom({.nextPlay = NextPick::VoteRandom, .nextCourse = NextPick::VoteRandom});
  t.Run(0.5);
  CHECK(c.Room().Votes() && c.Picker(c.Room().nextCourse) == net::kNobody);
  drawn.clear();
  for (u32 chance = 1; chance <= 40; ++chance) drawn.insert(host.CountVotes(any, chance).courses.Won()->id);
  CHECK(drawn.size() == 3);
  host.SetRoom({.nextPlay = NextPick::Vote, .nextCourse = NextPick::Vote});
  c.SetPlays({"game"});
  t.Run(1.0);
  vote = host.CountVotes(any, 7);
  CHECK(vote.plays.choices.size() == 1 && host.EverybodyHas("game") && !host.EverybodyHas("other"));
  // Who is ready goes again; the votes are over with it.
  host.SetMine("game/rider/x", "", false, true), a.SetMine("game/rider/y", "", true, true);
  t.Run(0.5);
  host.Start(Party::Who::Ready, {"game", two.courseId}, vote);
  t.Run(1.0);
  CHECK(b.Event().courseId == two.courseId && b.Vote() == vote && a.Vote() == vote);
  CHECK(host.Racing() && !b.Racing() && host.Turn() == 2 && c.Turn() == 2 && !host.Next(any) && a.Find(c.Me())->pick.Empty());

  // Who isn't in it can look on, also long after it began and at who is through already.
  for (Party* p : {&host, &a}) p->Loaded(3.0);
  const auto rides = [](size_t, Party& p) {
    if (p.Racing() && p.Clock()) p.SendRider(SomeRider(static_cast<float>(*p.Clock()) * 20.0f, 0.0f), *p.Clock(), 500.0f);
  };
  t.Run(40.0, rides);
  a.Finish(33.0, 70);
  t.Run(1.0, rides);
  CHECK(b.CanLookOn() && !host.CanLookOn() && !b.LooksOn());
  b.LookOn();
  t.Run(2.0, rides);
  CHECK(b.LooksOn() && !b.Racing() && b.Clock() && std::abs(*b.Clock() - *host.Clock()) < 0.05);
  const RiderState* const seen = b.Clock() ? b.RiderOf(host.Me()) : nullptr;
  CHECK(seen && std::abs(seen->board.offset.x - static_cast<float>(*host.Clock()) * 20.0f) < 2.0f && !seen->bones.empty());
  CHECK(b.Find(a.Me())->time == 33.0 && b.Find(a.Me())->points == 70);
  b.LeaveRace();  // for them alone
  t.Run(0.5, rides);
  CHECK(!b.LooksOn() && b.CanLookOn() && host.RaceOn() && host.Racing());

  // With nobody ready any more, those who are still in it go again, and not who left.
  for (Party* p : {&host, &a, &b, &c}) p->SetMine("game/rider/x", "", false, true);
  host.Finish(44.0, 0);
  t.Run(0.5);
  CHECK(host.CanStart(Party::Who::Ready));
  host.Start(Party::Who::Ready);
  t.Run(1.0);
  CHECK(host.Racing() && a.Racing() && !b.Racing() && !b.LooksOn() && !c.Racing());
}

// With many of them, everybody hears every time of those close by and now and then of the others, and what the host sends stays
// within what a home's line takes.
void ManyRide(size_t count, double mostMbit) {
  Together t(count);
  t.net.lossPercent = t.net.doublePercent = 0;
  t.Run(3.0);
  Party& host = *t.all[0];
  host.SetComputers({"game/rider/c1", "game/rider/c2"});
  host.SetRoom({.most = static_cast<u8>(count)});
  host.SetEvent({"game", "game/course/one", "", EventKind::Race, 2});
  for (auto& p : t.all) p->SetMine("game/rider/x", "", true, true);
  t.Run(1.0);
  CHECK(host.Members().size() == count && host.CanStart());
  host.Start();
  t.Run(1.0);
  CHECK(host.Members().size() == count);  // no room for the computer riders
  for (auto& p : t.all) p->Loaded(1.0);
  t.Run(3.0);
  const auto ride = [](size_t i, Party& p) {
    RiderState rider = SomeRider(static_cast<float>(i) * 40.0f + static_cast<float>(*p.Clock()) * 20.0f, 0.0f);
    rider.velocity = {20, 0, 0};
    p.SendRider(rider, *p.Clock(), 1000.0f);
  };
  t.Run(3.0, ride);
  const size_t before = t.net.sentFrom[100];
  t.Run(5.0, ride);
  const double mbit = static_cast<double>(t.net.sentFrom[100] - before) * 8.0 / 5.0 / 1e6;
  std::printf("    the host of %zu sends %.1f Mbit/s\n", count, mbit);
  CHECK(mbit < mostMbit);
  for (size_t who : {size_t{1}, count - 1}) {  // the last of them as well, near and far
    for (size_t of = 0; of < count; ++of) {
      if (of == who) continue;
      const RiderState* seen = t.all[who]->RiderOf(t.all[of]->Me());
      CHECK(seen && std::abs(seen->board.offset.x - (static_cast<float>(of) * 40.0f + static_cast<float>(*t.all[who]->Clock()) * 20.0f)) < 2.0f);
    }
  }
}
SSX_TEST(PartiesOfManyStayWithinTheLine) { ManyRide(16, 8.0), ManyRide(32, 20.0); }

// Somebody loses the connection in a race and comes back to it; then the host goes, and the race goes on without it.
SSX_TEST(PartiesOutliveLostConnections) {
  Together t(3);
  for (auto& p : t.all) p->SetGoesOn(true);
  t.Run(3.0);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2];
  host.SetComputers({"game/rider/c1"});
  host.SetEvent({"game", "game/course/one", "", EventKind::Race, 1});
  t.Run(1.0);
  host.SetMine("game/rider/x", "", true, true), a.SetMine("game/rider/y", "", true, true), b.SetMine("game/rider/z", "", true, true);
  t.Run(1.0);
  host.Start();
  t.Run(0.5);
  for (auto& p : t.all) p->Loaded(1.0);
  t.Run(3.0);
  const auto ride = [&](size_t i, Party& p) {
    if (const auto clock = p.Clock()) p.SendRider(SomeRider(static_cast<float>(*clock) * 20.0f, static_cast<float>(i)), *clock, 500.0f);
  };
  t.Run(4.0, ride);
  CHECK(a.RiderOf(b.Me()) && b.RiderOf(a.Me()) && a.Find(b.Me())->signal != Signal::Lost && a.Find(b.Me())->ping > 0.05f);
  // The host's own is the one to a server, which the others hear of; without one nothing is known of it.
  CHECK(b.Find(host.Me())->ping < 0.0f && b.Find(host.Me())->signal == Signal::Good);
  host.SetServerPing(0.215);
  t.Run(2.0);
  CHECK(std::abs(b.Find(host.Me())->ping - 0.215f) < 0.002f && b.Find(host.Me())->signal == Signal::Poor && host.Find(host.Me())->signal == Signal::Poor);

  // b is out of reach for 15 seconds, and finishes meanwhile.
  const net::PlayerId bId = b.Me();
  const auto cut = [&] { std::erase_if(t.net.flying, [](const FakeNetwork::Packet& p) { return p.from.port == 102 || p.to.port == 102; }); };
  t.Run(15.0, [&](size_t i, Party& p) { ride(i, p), cut(); });
  CHECK(a.Find(bId)->signal == Signal::Lost && host.Find(bId)->signal == Signal::Lost && b.Find(host.Me())->signal == Signal::Lost);
  CHECK(b.Racing() && a.Find(bId)->here && !a.RiderOf(bId));
  b.Finish(61.5, 10);
  t.Run(3.0, ride);
  CHECK(b.Racing() && a.RiderOf(bId) && a.Find(bId)->time && std::abs(*a.Find(bId)->time - 61.5) < 1e-6 && a.Find(bId)->signal != Signal::Lost);
  CHECK(b.RiderOf(a.Me()) && b.RiderOf(host.Me()));
  bool lost = false, back = false;
  for (const Party::News& n : a.TakeNews()) lost = lost || n.kind == Party::News::Kind::Lost, back = back || n.kind == Party::News::Kind::Back;
  CHECK(lost && back);

  // The host's machine is gone without a word.
  const double clock = *a.Clock(), apart = *b.Clock() - clock, at = t.net.now;
  t.all.erase(t.all.begin()), t.ahead.erase(t.ahead.begin());
  std::erase_if(t.net.flying, [](const FakeNetwork::Packet& p) { return p.from.port == 100; });
  t.Run(20.0, ride);
  CHECK(a.IsHost() && !b.IsHost() && b.HostId() == a.Me() && a.Members().size() == 3 && b.Members().size() == 3);  // with the computer rider
  CHECK(a.Racing() && b.Racing() && a.RaceOn() && b.RaceOn() && b.RiderOf(a.Me()));
  CHECK(a.MovesComputers() && !b.MovesComputers() && a.Find(Party::kFirstComputer)->here && b.Find(Party::kFirstComputer)->here);
  CHECK(std::abs(*a.Clock() - clock - (t.net.now - at)) < 0.1 && std::abs(*b.Clock() - *a.Clock() - apart) < 0.1);
  a.Finish(70.0, 20);
  t.Run(1.0);
  CHECK(b.Find(a.Me())->time && !b.AllDone());
  a.Finish(71.0, 0, Party::kFirstComputer);
  t.Run(1.0);
  CHECK(b.Find(Party::kFirstComputer)->time && b.AllDone() && a.AllDone() && b.Event() == a.Event());
  // And it can start the next.
  CHECK(a.CanStart());
  a.Start();
  t.Run(1.0);
  CHECK(a.Racing() && b.Racing() && b.Round() == a.Round() && b.GetStage() == Party::Stage::Loading);
  a.Loaded(1.0), b.Loaded(1.0);
  t.Run(3.0);
  CHECK(a.Clock() && b.Clock() && std::abs(*a.Clock() - *b.Clock()) < 0.05);
}

// The host rides computer riders for everybody: the others get them like players, but only from the host.
SSX_TEST(PartiesHaveComputerRiders) {
  Together t(2);
  t.Run(3.0);
  Party &host = *t.all[0], &a = *t.all[1];
  host.SetComputers({"game/rider/c1", "game/rider/c2", "game/rider/c3"});
  host.SetEvent({"game", "game/course/one", "", EventKind::Race, 2, true});
  host.SetMine("game/rider/x", "", false, true);
  a.SetMine("game/rider/y", "", true, true);
  t.Run(1.0);
  CHECK(a.Event() == host.Event() && a.Event().opponents == 2 && a.Event().mirrored);
  host.Start();
  t.Run(1.0);
  const net::PlayerId first = Party::kFirstComputer, second = Party::kFirstComputer + 1;
  for (Party* p : {&host, &a}) {
    CHECK(p->Members().size() == 4 && p->Find(first) && p->Find(first)->computer && p->Find(second)->characterId == "game/rider/c2");
    CHECK(!p->Find(Party::kFirstComputer + 2));
  }
  host.Loaded(1.0);
  a.Loaded(1.0);
  t.Run(3.0);
  CHECK(host.Clock() && a.Clock() && *a.Clock() > 0.0);
  t.Run(1.0, [&](size_t i, Party& p) {
    if (i != 0) return;
    RiderState bot = SomeRider(5.0f, 0.0f);
    bot.velocity = {};  // or it is seen on from there
    p.SendRider(bot, *p.Clock(), 500.0f, first);
  });
  const RiderState* seen = a.RiderOf(first);
  CHECK(seen && std::abs(seen->board.offset.x - 5.0f) < 1.0f && std::abs(a.Find(first)->left - 500.0f) < 0.01f);
  // Only the host speaks for them.
  a.SendRider(SomeRider(9.0f, 0.0f), *a.Clock(), 1.0f, first);
  a.Finish(30.0, 0, first);
  t.Run(0.5);
  CHECK(!host.Find(first)->time && !a.Find(first)->time);
  host.Finish(42.5, 1200, second);
  t.Run(0.5);
  CHECK(a.Find(second)->time && std::abs(*a.Find(second)->time - 42.5) < 1e-6 && a.Find(second)->points == 1200);
  CHECK(a.EndsAt() && std::abs(*a.EndsAt() - (42.5 + Party::kToFinish)) < 1e-6);
  // A blow on one of them goes to the host.
  const u8 blow[] = {7};
  a.SendBlow(first, blow);
  t.Run(1.0);
  const auto taken = host.TakeBlows();
  CHECK(taken.size() == 1 && taken[0].from == a.Me() && taken[0].to == first && a.TakeBlows().empty());
  // And they are there for this round alone.
  host.SetEvent({"game", "game/course/one", "", EventKind::Slopestyle, 0});
  host.LeaveRace();
  a.SetMine("game/rider/y", "", false, true);
  t.Run(0.5);
  a.SetMine("game/rider/y", "", true, true);
  t.Run(1.0);
  host.Start();
  t.Run(1.0);
  CHECK(!a.Find(first) && !host.Find(first) && a.Members().size() == 2);
  // An event for points goes on to its limit after the first finish; without one it has the minute that a race has.
  host.Loaded(1.0), a.Loaded(1.0);
  t.Run(6.0);
  host.Finish(3.0, 100);
  t.Run(0.5);
  CHECK(a.EndsAt() && host.EndsAt());
  a.SetTimeLimit(90.0), host.SetTimeLimit(90.0);
  CHECK(!a.EndsAt() && !host.EndsAt() && !a.Out(*a.Find(a.Me())));
  // Whoever runs out of time comes after those who finished, whatever they scored.
  RiderState rider = SomeRider(0.0f, 0.0f);
  rider.points = 5000;
  for (int i = 0; i < 10; ++i) a.SendRider(rider, *a.Clock(), 500.0f), t.Run(0.1);  // some get lost
  CHECK(host.Standings()[0]->id == a.Me() && host.Standings()[0]->points == 5000);
  a.SetTimeLimit(*a.Clock()), host.SetTimeLimit(*host.Clock());
  CHECK(host.Out(*host.Find(a.Me())) && host.Standings()[0]->id == host.Me() && a.Standings()[0]->id == host.Me());
  // In a knockdown they only stop then, and what they have counts.
  CHECK(TimeUpCounts(EventKind::Knockdown) && !TimeUpCounts(EventKind::Slopestyle));
  // It goes by hits less falls, which can be below nothing.
  const auto worth = [](u16 hits, u16 falls) { return WorthOf(EventKind::Knockdown, Knocks{hits, falls}.Points()); };
  CHECK(worth(3, 1) == 2 && worth(0, 4) == -4 && worth(9, 9) == worth(0, 0) && Knocks::Of(Knocks{7, 300}.Points()).falls == 300);

  // Leaving takes no result away: from who finished, or who was in a knockdown until its time was up.
  a.Finish(50.0, 7000);
  t.Run(0.5);
  a.LeaveRace();
  t.Run(0.5);
  CHECK(!host.Find(a.Me())->here && host.Find(a.Me())->Counts() && host.Standings()[0]->id == a.Me() && host.Standings()[0]->points == 7000);
  host.SetEvent({"game", "game/course/one", "", EventKind::Knockdown, 0});
  host.LeaveRace();
  t.Run(0.5);
  a.SetMine("game/rider/y", "", false, true);
  t.Run(0.5);
  a.SetMine("game/rider/y", "", true, true);
  t.Run(1.0);
  host.Start();
  t.Run(1.0);
  CHECK(host.Find(a.Me())->here && !host.Find(a.Me())->time);
  host.Loaded(1.0), a.Loaded(1.0);
  t.Run(6.0);
  a.SetTimeLimit(90.0), host.SetTimeLimit(90.0);
  rider.points = Knocks{3, 1}.Points();
  for (int i = 0; i < 10; ++i) a.SendRider(rider, *a.Clock(), 500.0f), t.Run(0.1);
  host.SetTimeLimit(*host.Clock());
  const net::PlayerId gone = a.Me();
  t.all.pop_back();
  t.Run(1.0);
  CHECK(!host.Find(gone) && host.Standings()[0]->id == gone && host.Standings()[0]->Counts() && Knocks::Of(host.Standings()[0]->points).hits == 3);
}

// What a machine heard of the others, given to a replay at the same steps, has them at the same places to the last bit, also
// when it was over a bad connection. It survives its file, and one that anybody may have made is refused.
SSX_TEST(ReplaysHaveTheOthersAsTheyWere) {
  Together t(3);
  t.Run(3.0);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2];
  host.SetEvent({"game", "game/course/one"});
  host.SetMine("game/rider/x", "", false, true), a.SetMine("game/rider/y", "", true, true), b.SetMine("game/rider/z", "+1", true, true);
  t.Run(1.0);
  host.Start();
  t.Run(1.0);
  for (auto& p : t.all) p->Loaded(1.0);
  t.Run(1.0);
  CHECK(a.Clock());
  constexpr double kStep = 1.0 / 60.0;
  Replay replay;
  Tape& tape = replay.tape;
  tape.me = a.Me(), tape.startedAt = *a.Clock();
  for (const Party* p : {&host, &b}) tape.riders.push_back({.id = p->Me(), .name = "Other", .characterId = "game/rider/x"});
  replay.run.madeBy = "0.0.3 (abcdef0)";
  replay.run.gameId = "game", replay.run.courseId = "game/course/one", replay.run.characterId = "game/rider/y";
  replay.results = {{.name = "Zo\xC3\xAB", .characterId = "game/rider/y", .me = true, .time = 61.5, .points = 7}, {.name = "Other", .out = true}};

  // How everybody is after a step, all of it in one number.
  const auto sum = [&](Party& p, double at) {
    u16 all = 0;
    for (const net::PlayerId id : {host.Me(), b.Me()}) {
      const RiderState* r = p.RiderOf(id, nullptr, at);
      const PartyMember* m = p.Find(id);
      if (r) all = Ghost::SumOf(*r, all);
      all = static_cast<u16>(all * 31 + (m ? m->points + (m->here ? 5 : 0) + (m->time ? 9 : 0) + static_cast<u32>(m->left) : 3));
      for (const Placement& bone : r ? r->bones : std::vector<Placement>{}) all = static_cast<u16>(all * 31 + std::bit_cast<u32>(bone.offset.x) % 65521);
    }
    for (const Party::TakenBlow& blow : p.TakeBlows()) all = static_cast<u16>(all + blow.what[0] * 100 + blow.from);
    return all;
  };
  std::vector<u16> were;
  t.Run(9.0, [&](size_t i, Party& p) {
    const double clock = *p.Clock();
    if (p.Racing()) {
      RiderState rider = SomeRider(static_cast<float>(clock * 12.0), static_cast<float>(std::sin(clock)));
      rider.onRail = std::fmod(clock, 2.0) < 1.0;
      rider.points = static_cast<u32>(were.size());
      p.SendRider(rider, clock, 900.0f - static_cast<float>(clock));
    }
    if (i == 2 && were.size() == 200) p.SendBlow(a.Me(), std::vector<u8>{4, 5});
    if (i == 0 && were.size() == 300) p.Finish(8.25, 1234);
    if (i == 2 && were.size() == 400) p.LeaveRace();
    if (i != 1) return;
    for (; tape.startedAt + static_cast<double>(were.size()) * kStep < clock;) {  // now and then two at once
      for (Tape::Heard& h : a.TakeHeard()) h.step = static_cast<u32>(were.size()), tape.heard.push_back(std::move(h));
      were.push_back(sum(a, tape.startedAt + static_cast<double>(were.size() + 1) * kStep));
      replay.run.Note({}, SomeRider(1.0f, 0.0f));
    }
  });
  CHECK(were.size() > 500 && tape.heard.size() > 200 && !a.Find(b.Me())->here && a.Find(host.Me())->time);

  const std::vector<u8> file = WriteReplay(replay);
  Replay read;
  std::string why;
  CHECK(ReadReplay(file, read, &why));
  CHECK(read.tape.heard.size() == tape.heard.size() && read.results.size() == 2 && read.results[0].name == "Zo\xC3\xAB" && read.results[0].time == 61.5 && read.results[1].out && !read.results[1].time);
  ReplayInfo info;
  CHECK(ReadReplayInfo(std::span(file).first(std::min(file.size(), kReplayInfo)), info) && info.courseId == "game/course/one" && info.results[0].me && info.madeBy == "0.0.3 (abcdef0)");
  CHECK(read.run.time == 61.5 && read.run.points == 7);  // which files up to 0.0.4 don't have with the run
  CHECK(VersionNumber(info.madeBy) == "0.0.3" && VersionNumber("").empty() && VersionNumber("<b>9 9").empty());
  CHECK(GhostMadeBy(WriteGhost(read.run)) == info.madeBy && GhostMadeBy(std::span(file).first(40)).empty());
  std::vector<u8> older = file;  // from before others were shown where they are now
  older[8] = 1;
  Sha1 sum1;
  sum1.Update(older.data(), older.size() - 20);
  const auto digest1 = sum1.Finish();
  std::copy(digest1.begin(), digest1.end(), older.end() - 20);
  Replay old;
  CHECK(ReadReplay(older, old, &why) && old.run.riding != read.run.riding && old.tape.heard.size() == tape.heard.size() && ReadReplayInfo(older, info) && info.riding == old.run.riding);
  const auto again = Party::Replay(read.tape, {"game", "game/course/one"}, 5, "Me");
  CHECK(again->Racing() && again->Me() == a.Me() && again->Seed() == 5u);
  size_t next = 0, otherwise = 0;
  for (size_t step = 0; step < were.size(); ++step) {
    const double at = read.tape.startedAt + static_cast<double>(step + 1) * kStep;
    again->SetClock(at);
    for (; next < read.tape.heard.size() && read.tape.heard[next].step <= step; ++next) again->Play(read.tape.heard[next]);
    if (sum(*again, at) != were[step]) ++otherwise;
  }
  CHECK(otherwise == 0 && again->Standings().size() == 3 && again->Standings()[0]->id == host.Me());

  std::mt19937 chance(3);
  for (size_t size = 0; size < file.size(); size += 1 + size / 20) CHECK(!ReadReplay(std::span(file).first(size), read, &why) && (size > 100 || !ReadReplayInfo(std::span(file).first(size), info)));
  for (int i = 0; i < 40; ++i) {  // with a sum that fits: whatever is taken makes sense
    std::vector<u8> bad = file;
    bad[8 + chance() % (bad.size() - 28)] = static_cast<u8>(chance());
    Sha1 made;
    made.Update(bad.data(), bad.size() - 20);
    const auto digest = made.Finish();
    std::copy(digest.begin(), digest.end(), bad.end() - 20);
    if (!ReadReplay(bad, read, &why)) continue;
    const auto party = Party::Replay(read.tape, {}, 1, {});
    for (const Tape::Heard& h : read.tape.heard) party->Play(h);
    CHECK(read.tape.riders.size() <= kMostOpponentsKept);
  }
}

// A room of the server's (room/): nobody hosts, and the party gets from one race to the next by itself.
SSX_TEST(RoomsRunThemselves) {
  // Its list is the lobby's, and its choices those that the lobby starts with: it has no style to ask.
  const std::vector<room::Map> maps = room::AllMaps();
  const auto has = [&](const std::string& id) { return std::any_of(maps.begin(), maps.end(), [&](const room::Map& m) { return m.id == id; }); };
  CHECK(has(ssx3::OnlineCourseId("ARA1")) && has(ssx3::OnlinePeakCourseId(3)) && has(ssx3::OnlineMountainCourseId()) && has(tricky::OnlineCourseId("gari")) && has(ssx1::OnlineCourseId("untrack")));
  const std::pair<const char*, std::shared_ptr<const Style>> styles[] = {{"ssx3", ssx3::MakeOnlineStyle({})}, {"tricky", tricky::MakeOnlineStyle({})}, {"ssx", ssx1::MakeOnlineStyle({})}};
  for (const auto& [game, style] : styles) {
    EventChoices standard;
    for (const EventOption& o : style->Options()) {
      if (!o.forOpponents && !o.modifier) standard[o.key] = o.standard;
      CHECK(room::IsModifier(o.key) == o.modifier);
    }
    CHECK(room::StandardChoices(game) == WriteChoices(standard));
    CHECK(style->TimeLimit(ssx3::OnlineCourseId("ARA1"), {.kind = EventKind::Knockdown}, 3000.0f).has_value());  // on any game's course
  }

  Together t(4);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2], &c = *t.all[3];
  room::Keeper keeper(host, {.game = "tricky", .most = 5}, 5);
  host.SetChatPasses(false);  // which changes nothing of what follows
  const auto keep = [&](size_t i, Party&) { if (i == 0) keeper.Update(t.net.now + t.ahead[0]); };
  t.Run(2.0, keep);
  // Only the players are there for anybody, and the room has none of the places.
  CHECK(host.Members().size() == 3 && a.Members().size() == 3 && !a.Find(a.HostId()) && !host.Find(host.Me()));
  CHECK(a.Room().server && a.Room().most == 5 && a.Event() == host.Event() && ContentGame(a.Event().courseId) == "tricky");
  // Somebody is there, so it begins within three minutes.
  CHECK(a.StartsIn() && *a.StartsIn() > 170.0 && *a.StartsIn() <= 180.0 && host.GetStage() == Party::Stage::Lobby);
  c.SetPlays({"ssx3"});  // who hasn't got everything
  for (Party* p : {&a, &b}) p->SetPlays({"ssx3", "tricky"}), p->SetMine("game/rider/x", {}, false, true);
  a.SetPick(a.Turn(), {"ssx3", "ssx3/course/ARA1"});
  b.SetPick(b.Turn(), {"ssx3", "tricky/course/gari"});  // which one of them can't
  a.SetMine("game/rider/x", {}, true, true);
  t.Run(2.0, keep);
  CHECK(a.StartsIn() && b.StartsIn() && *b.StartsIn() > 170.0 && *b.StartsIn() < 180.0 && std::abs(*a.StartsIn() - *host.StartsIn()) < 0.2);
  b.SetMine("game/rider/x", {}, true, true);
  c.SetMine("game/rider/x", {}, true, true);
  t.Run(8.0, keep);
  CHECK(host.GetStage() == Party::Stage::Loading && a.Racing() && b.Racing() && c.Racing() && a.Round() == host.Round());
  CHECK(a.Event().playId == "ssx3" && a.Event().courseId == "ssx3/course/ARA1" && a.Event() == host.Event() && ReadChoices(a.Event().choices).at("abilities") == "11");
  CHECK(keeper.About() == "ssx3/course/ARA1 race 1 ssx3" && a.Vote().courses.Won() && a.Vote().courses.Won()->id == "ssx3/course/ARA1");
  for (Party* p : {&a, &b, &c}) p->SetTimeLimit(120.0), p->Loaded(1.0);
  c.SetTimeLimit(2.0);  // nobody can end it for the others
  t.Run(3.0, keep);
  CHECK(host.GetStage() == Party::Stage::Racing && a.Clock() && std::abs(*a.Clock() - *host.Clock()) < 0.05);
  // An admin's choice waits until it is over; nonsense is nothing.
  CHECK(!keeper.Pick("ssx3/course/NOPE", "race") && !keeper.Pick("ssx3/course/MOUNTAIN", "race") && !keeper.Pick("ssx3/course/ARA1", "tennis") && keeper.Pick("ssx/course/snow", "mirror-race"));
  const auto ride = [&](size_t i, Party& p) {
    if (i > 0 && p.Racing() && p.Clock()) p.SendRider(SomeRider(static_cast<float>(*p.Clock()) * 20.0f, 0.0f), *p.Clock(), 500.0f);
    keep(i, p);
  };
  t.Run(6.0, ride);
  CHECK(a.RiderOf(b.Me()) && b.RiderOf(c.Me()) && !a.AllDone());  // through a room that rides nowhere
  a.Finish(6.0, 0), b.Finish(6.5, 0);
  c.LeaveRace();
  t.Run(8.0, keep);
  CHECK(host.AllDone() && host.RaceOn() && a.RaceOn() && a.Standings().size() == 3 && a.Standings()[0]->id == a.Me());
  t.Run(15.0, keep);
  CHECK(!host.RaceOn() && !a.RaceOn() && !a.Racing() && a.GetStage() == Party::Stage::Lobby && b.GetStage() == Party::Stage::Lobby);
  CHECK(a.Event().courseId == "ssx/course/snow" && a.Event().mirrored && keeper.About() == "ssx/course/snow mirror-race 0 ssx3");
  // That is played whatever they vote for, once they are ready again, and at once if the admin says so. A race that all leave is over.
  for (Party* p : {&a, &b}) p->SetMine("game/rider/x", {}, false, true);
  c.SetMine("game/rider/x", {}, false, false);
  t.Run(1.0, keep);
  a.SetPick(a.Turn(), {"ssx3", "ssx3/course/ARA1"});
  t.Run(1.0, keep);
  keeper.Start();
  t.Run(1.0, keep);
  CHECK(a.Racing() && b.Racing() && !c.Racing() && c.RaceOn() && a.Event().courseId == "ssx/course/snow" && a.Vote().Empty());
  a.LeaveRace(), b.LeaveRace();
  t.Run(1.0, keep);
  CHECK(host.GetStage() == Party::Stage::Lobby && !c.RaceOn());
  // Nor does one go on for ever that nobody finishes, or that the admin ends.
  keeper.Start();
  t.Run(1.0, keep);
  for (Party* p : {&a, &b}) p->Loaded(0.0);
  t.Run(2.0, keep);
  CHECK(a.Racing() && host.GetStage() == Party::Stage::Racing);
  // An event's own time limit counts, however long, and without one that somebody still gets nearer to the finish.
  a.SetTimeLimit(1000.0);
  t.Run(950.0, keep);
  CHECK(a.Racing() && host.RaceOn());
  t.Run(80.0, keep);
  CHECK(!a.Racing() && !host.RaceOn());
  keeper.Start();
  t.Run(1.0, keep);
  for (Party* p : {&a, &b}) p->Loaded(0.0);
  const double from = t.net.now;
  t.Run(950.0, [&](size_t i, Party& p) {
    if (i == 1 && p.Racing() && p.Clock()) p.SendRider(SomeRider(0.0f, 0.0f), *p.Clock(), 9000.0f - static_cast<float>(std::min(t.net.now - from, 200.0)) * 20.0f);
    keep(i, p);
  });
  CHECK(a.Racing() && host.RaceOn());
  t.Run(170.0, keep);
  CHECK(!a.Racing() && !host.RaceOn());
  keeper.Start();
  t.Run(1.0, keep);
  for (Party* p : {&a, &b}) p->Loaded(0.0);
  t.Run(2.0, keep);
  CHECK(a.Racing() && host.GetStage() == Party::Stage::Racing);
  keeper.End();
  t.Run(1.0, keep);
  CHECK(!a.Racing() && !b.Racing() && !a.RaceOn() && a.GetStage() == Party::Stage::Lobby);
  // Computer riders are moved by whose room it is, and only that one is asked for them.
  b.OfferComputers({{"ssx3", {"ssx3/rider/x", "ssx3/rider/y"}}});
  c.OfferComputers({{"ssx3", {"ssx3/rider/z"}}});
  keeper.SetOwner(*host.AddressOf(b.Me()));
  t.Run(1.0, keep);
  CHECK(a.Event().playId == "ssx3" && a.Event().opponents == 2);
  keeper.Start();
  t.Run(1.0, keep);
  for (Party* p : {&a, &b, &c}) p->Loaded(0.0);
  t.Run(3.0, keep);
  const net::PlayerId computer = Party::kFirstComputer;
  CHECK(b.MovesComputers() && !a.MovesComputers() && !host.MovesComputers() && a.Find(computer + 1) && a.Find(computer)->computer && !a.Find(computer + 2));
  const auto rides = [&](size_t i, Party& p) {
    if (i > 0 && p.Racing() && p.Clock()) {  // the first one tries it too
      for (const net::PlayerId id : {p.Me(), computer}) p.SendRider(SomeRider(static_cast<float>(*p.Clock()) * 20.0f, 0.0f), *p.Clock(), 500.0f, id == p.Me() ? net::kNobody : id);
    }
    keep(i, p);
  };
  t.Run(3.0, rides);
  CHECK(a.RiderOf(computer) && c.RiderOf(computer) && a.RiderOf(b.Me()));
  const std::array<u8, 1> hit{5};
  a.SendBlow(computer, hit), a.Finish(3.0, 0, computer), b.Finish(4.0, 0, computer + 1);
  t.Run(1.0, rides);
  const auto blows = b.TakeBlows();
  CHECK(blows.size() == 1 && blows[0].to == computer && c.TakeBlows().empty() && !c.Find(computer)->time && c.Find(computer + 1)->time);
  // Who has them leaves: another rider takes those on their way over, and without anybody they are out. c only looks on.
  b.LeaveRace();
  t.Run(1.0);
  CHECK(a.Find(computer)->here && c.Find(computer)->here && a.RaceOn() && a.MovesComputers() && !c.MovesComputers() && !host.MovesComputers());
  t.Run(1.0, [&](size_t i, Party& p) {
    if (i == 1 && p.Clock()) p.SendRider(SomeRider(700.0f, 0.0f), *p.Clock(), 123.0f, computer);
    keep(i, p);
  });
  CHECK(c.RiderOf(computer) && c.RiderOf(computer)->board.offset.x > 690.0f && std::abs(c.Find(computer)->left - 123.0f) < 0.01f);
  a.LeaveRace();
  t.Run(1.0, keep);
  CHECK(!c.Find(computer)->here && c.Find(computer + 1)->here && !c.MovesComputers());
  keeper.End();
  t.Run(1.0, keep);
  // Nobody presses Ready: it begins all the same.
  t.Run(170.0, keep);
  CHECK(!a.RaceOn() && a.StartsIn() && *a.StartsIn() < 11.0);
  bool still = true;
  const auto leaves = [&](size_t i, Party& p) {
    if (i == 1 && still) p.SetMine("game/rider/x", {}, true, true);  // said again after everything
    keep(i, p);
  };
  t.Run(12.0, leaves);
  CHECK(a.Racing() && b.Racing());
  for (Party* p : {&a, &b, &c}) p->Loaded(0.0);
  t.Run(2.0, leaves);
  // What a game up to 0.0.304 does: whoever leaves early is still "ready", which was for that race. Others ride on meanwhile.
  c.SetMine("game/rider/x", {}, false, false);
  a.LeaveRace();
  t.Run(5.0, leaves);
  CHECK(a.RaceOn() && b.Racing() && host.Find(a.Me())->ready);
  b.LeaveRace(), c.LeaveRace();
  for (Party* p : {&b, &c}) p->SetMine("game/rider/x", {}, true, true);
  t.Run(30.0, leaves);
  CHECK(host.Find(a.Me())->ready && host.GetStage() == Party::Stage::Lobby && a.StartsIn() && *a.StartsIn() > 145.0);
  // Ready anew counts; and so does somebody who finished as usual and wasn't ready in between.
  still = false;
  a.SetMine("game/rider/x", {}, false, true);
  t.Run(0.5, keep);  // on a line that loses a tenth of everything
  a.SetMine("game/rider/x", {}, true, true);
  t.Run(1.0, keep);
  for (Party* p : {&b, &c}) p->SetMine("game/rider/x", {}, false, true);
  t.Run(2.0, keep);
  CHECK(a.StartsIn() && *a.StartsIn() > 130.0);
  for (Party* p : {&b, &c}) p->SetMine("game/rider/x", {}, true, true);
  t.Run(1.0, keep);
  CHECK(a.StartsIn() && *a.StartsIn() <= 5.0);
  // And at once for whoever wasn't during the race: it is played on another map, which takes everybody's away.
  const std::string before = a.Event().courseId;
  t.Run(6.0, keep);
  CHECK(a.Racing() && a.Event().courseId != before && !host.Find(a.Me())->ready && !host.Find(b.Me())->ready);
  for (Party* p : {&a, &b, &c}) p->SetMine("game/rider/x", {}, false, true), p->Loaded(0.0);
  t.Run(3.0, keep);
  for (Party* p : {&a, &b, &c}) p->LeaveRace();
  t.Run(2.0, keep);
  CHECK(a.GetStage() == Party::Stage::Lobby && a.StartsIn() && *a.StartsIn() > 170.0);
  for (Party* p : {&a, &b, &c}) p->SetMine("game/rider/x", {}, true, true);
  t.Run(1.0, keep);
  CHECK(a.StartsIn() && *a.StartsIn() <= 15.0);
}

SSX_TEST(WhoMadeARoomSetsIt) {
  Together t(3);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2];
  room::Keeper keeper(host, {.game = "ssx3", .most = 4}, 5);
  const auto keep = [&](size_t i, Party&) { if (i == 0) keeper.Update(t.net.now + t.ahead[0]); };
  t.Run(2.0, keep);
  for (Party* p : {&a, &b}) p->SetPlays({"ssx3", "tricky"}), p->SetMine("game/rider/x", {}, false, true);
  keeper.SetOwner(*host.AddressOf(a.Me()));
  t.Run(1.0, keep);
  CHECK(a.Keeps() && !b.Keeps() && !host.Keeps() && !a.Wishes());
  // Nobody else has a say, and what makes no sense changes nothing.
  const PartyEvent was = a.Event();
  b.Wish({.event = PartyEvent{.playId = "tricky", .courseId = "tricky/course/gari"}});
  a.Wish({.event = PartyEvent{.playId = "tennis", .courseId = "ssx3/course/MOUNTAIN"}});
  CHECK(a.Wishes() && !b.Wishes());
  t.Run(1.0, keep);
  CHECK(!a.Wishes() && a.Event() == was && host.Event() == was);
  // A lot at once: the last of it counts. A room keeps within what the server lets it have, and is there for everybody to see.
  for (const u16 seconds : {u16{30}, u16{120}, u16{300}}) a.Wish({.room = PartyRoom{.most = 16, .open = true, .toFinish = seconds, .nextPlay = NextPick::Host, .nextCourse = NextPick::Host, .chat = false, .listed = Listed::No}});
  a.Wish({.event = PartyEvent{.playId = "tricky", .courseId = "tricky/course/gari", .choices = "abilities=50", .kind = EventKind::Slopestyle, .mirrored = true}});
  t.Run(2.0, keep);
  CHECK(!a.Wishes() && !b.Room().chat && b.Room().most == 6 && b.Room().toFinish == 300 && b.Room().nextPlay == NextPick::Host && b.Room().nextCourse == NextPick::Host && b.Room().server);
  CHECK(b.Event().playId == "tricky" && b.Event().courseId == "tricky/course/gari" && b.Event().mirrored && b.Event().kind == EventKind::Slopestyle && ReadChoices(b.Event().choices).at("abilities") == "50");
  CHECK((keeper.HowListed() == room::Keeper::Listing{6, true, Listed::No}) && b.StartsIn());
  // During a race it waits. In a vote for another game that one's rules are theirs too, or the usual ones.
  keeper.Start();
  t.Run(1.0, keep);
  CHECK(a.RaceOn() && a.Event().courseId == "tricky/course/gari");
  a.LeaveRace();
  a.Wish({.room = PartyRoom{.open = false, .nextPlay = NextPick::Vote, .nextCourse = NextPick::Vote}});
  t.Run(1.0, keep);
  CHECK(a.Wishes() && b.Room().nextPlay == NextPick::Host && b.Room().nextCourse == NextPick::Host && b.RaceOn());
  b.LeaveRace();
  t.Run(1.0, keep);
  CHECK(!a.Wishes() && b.Room().nextPlay == NextPick::Vote && b.Room().nextCourse == NextPick::Vote && !b.Room().open && b.Room().listed == Listed::No);
  // Modifiers are only for where somebody picks for all.
  a.Wish({.event = PartyEvent{.playId = "ssx3", .courseId = "ssx3/course/ARA1", .choices = "abilities=3;boost=endless"}});
  t.Run(1.0, keep);
  a.Wish({.event = PartyEvent{.playId = "tricky", .courseId = "tricky/course/gari", .choices = "abilities=0;collisions=off"}});
  t.Run(1.0, keep);
  for (Party* p : {&a, &b}) p->SetPick(p->Turn(), {"ssx3", "ssx3/course/ARA1"});
  t.Run(1.0, keep);
  keeper.Start();
  t.Run(1.0, keep);
  CHECK(b.RaceOn() && b.Event().playId == "ssx3" && b.Event().courseId == "ssx3/course/ARA1" && ReadChoices(b.Event().choices).at("abilities") == "3" && !ReadChoices(b.Event().choices).contains("boost"));
  CHECK(!RidersCollide({.choices = ReadChoices(b.Event().choices)}));  // what every game has stays with another one
  // Whoever won picks the next one, and once its maker is gone the room is as they left it, but nobody is locked out.
  a.Wish({.room = PartyRoom{.open = false, .nextPlay = NextPick::Winner, .nextCourse = NextPick::Winner}});
  for (Party* p : {&a, &b}) p->Loaded(0.0);
  t.Run(4.0, keep);
  b.Finish(3.0, 0), a.Finish(3.5, 0);
  t.Run(23.0, keep);
  CHECK(!a.RaceOn() && b.Picker(NextPick::Winner) == b.Me() && !b.Room().open);
  b.SetPick(b.Turn(), {"tricky", "tricky/course/gari"});
  t.Run(1.0, keep);
  CHECK(a.Event().playId == "tricky" && a.Event().courseId == "tricky/course/gari" && ReadChoices(a.Event().choices).at("abilities") == "0" && a.StartsIn());
  // An admin gives it to somebody else, with more players, and takes it back.
  keeper.TakeControl(host.AddressOf(b.Me()), 32);
  t.Run(1.0, keep);
  CHECK(b.Keeps() && !a.Keeps() && b.Room().nextPlay == NextPick::Winner && b.Room().nextCourse == NextPick::Winner);
  b.Wish({.room = PartyRoom{.most = 40, .nextPlay = NextPick::Winner, .nextCourse = NextPick::Winner}}), a.Wish({.room = PartyRoom{.most = 2}});
  t.Run(1.0, keep);
  CHECK(a.Room().most == 32);
  keeper.TakeControl(std::nullopt, 0);
  t.Run(1.0, keep);
  CHECK(a.Keeps() && !b.Keeps() && a.Room().most == 32);
  // It ends as they leave. A room that is nobody's is then as it was at first.
  host.Drop(*host.AddressOf(a.Me()));
  t.Run(1.0, keep);
  CHECK(b.Room().open && b.Room().keeper == net::kNobody && b.Room().nextPlay == NextPick::Winner && b.Room().nextCourse == NextPick::Winner && b.Event().playId == "tricky");
}

SSX_TEST(RoomsKeepTheirKindOfEvent) {
  room::Setup setup;
  const std::string args[] = {"--next", "vote", "--event", "slopestyle"}, wrong[] = {"--event", "tennis"};
  CHECK(!room::ReadSetup(wrong, setup).empty() && room::ReadSetup(args, setup).empty());
  Together t(2);
  Party &host = *t.all[0], &a = *t.all[1];
  room::Keeper keeper(host, setup, 5);
  const auto keep = [&](size_t i, Party&) { if (i == 0) keeper.Update(t.net.now + t.ahead[0]); };
  a.SetPlays({"ssx3", "tricky", "ssx"}), a.SetMine("game/rider/x", {}, false, true);
  t.Run(2.0, keep);
  CHECK(a.Event().kind == EventKind::Slopestyle);
  keeper.TakeControl(host.AddressOf(a.Me()), 32);
  t.Run(1.0, keep);
  a.Wish({.event = PartyEvent{.playId = "ssx", .courseId = "ssx/course/snow", .kind = EventKind::Race}, .room = PartyRoom{.most = 20, .open = false, .nextPlay = NextPick::Host, .nextCourse = NextPick::Host}});
  t.Run(1.0, keep);
  CHECK(a.Keeps() && a.Event().kind == EventKind::Race && a.Room().most == 20 && !a.Room().open);
  // It keeps to a game, or to a map, where only the other one is voted on.
  for (const bool game : {true, false}) {
    a.Wish({.room = PartyRoom{.most = 20, .nextPlay = game ? NextPick::Host : NextPick::Vote, .nextCourse = game ? NextPick::Vote : NextPick::Host}});
    t.Run(2.0, keep);
    const PartyEvent was = a.Event();
    a.SetPick(a.Turn(), {"ssx3", "tricky/course/alaska"});
    t.Run(1.0, keep);
    keeper.Start();
    t.Run(1.0, keep);
    CHECK(a.RaceOn() && a.Event().playId == (game ? was.playId : "ssx3") && a.Event().courseId == (game ? "tricky/course/alaska" : was.courseId));
    CHECK(a.Vote().plays.choices.empty() == game && a.Vote().courses.choices.empty() != game);
    a.LeaveRace();
    t.Run(2.0, keep);
  }
  // Computer riders take only what the players leave free.
  a.OfferComputers({{"ssx", {"1", "2", "3", "4", "5"}}});
  a.Wish({.event = PartyEvent{.playId = "ssx", .courseId = "ssx/course/snow"}, .room = PartyRoom{.most = 4, .nextPlay = NextPick::Host, .nextCourse = NextPick::Host}});
  t.Run(1.0, keep);
  CHECK(a.Event().opponents == 3);
  keeper.TakeControl(std::nullopt, 0);
  t.Run(1.0, keep);
  CHECK(!a.Keeps() && a.Event().kind == EventKind::Slopestyle && a.Room().most == 6 && a.Room().open && a.Room().nextPlay == NextPick::Vote && a.Room().nextCourse == NextPick::Vote);
  const auto played = [&](const PartyPick& pick) {
    a.SetPick(a.Turn(), pick);
    t.Run(1.0, keep);
    keeper.Start();
    t.Run(1.0, keep);
    const PartyEvent event = a.Event();
    CHECK(a.Racing());
    a.LeaveRace();
    t.Run(1.0, keep);
    return event;
  };
  // Whatever a game has its map for.
  PartyEvent e = played({"ssx3", "ssx3/course/ARA1", EventKind::Race});
  CHECK(e.courseId == "ssx3/course/ARA1" && e.kind == EventKind::Slopestyle);
  CHECK(!keeper.KeepTo("tennis") && keeper.KeepTo("mirror-race"));
  t.Run(1.0, keep);
  CHECK(a.Event().kind == EventKind::Race && a.Event().mirrored);
  e = played({"tricky", "tricky/course/pipe", EventKind::Slopestyle});
  CHECK(e.courseId == "tricky/course/pipe" && e.kind == EventKind::Race && e.mirrored);
  // An admin's pick is for once, and the mountain only for a freeride.
  CHECK(keeper.Pick("ssx3/course/ARA1", "slopestyle"));
  CHECK(played({"ssx3", kAnyPick}).kind == EventKind::Slopestyle);
  CHECK(ContentGame(played({"ssx3", "tricky/*"}).courseId) == "tricky" && ContentGame(played({"ssx3", "ssx3/*"}).courseId) == "ssx3");
  CHECK(a.Event().kind == EventKind::Race && a.Event().mirrored);  // the lobby says so at once
  // Changed during a race, it holds for the next, and the lobby after that race says so.
  keeper.Start();
  t.Run(1.0, keep);
  CHECK(a.Racing() && keeper.KeepTo("slopestyle"));
  t.Run(1.0, keep);
  CHECK(a.Racing() && a.Event().kind == EventKind::Race);
  a.LeaveRace();
  t.Run(1.0, keep);
  CHECK(!a.Racing() && a.Event().kind == EventKind::Slopestyle && !a.Event().mirrored);
  CHECK(keeper.KeepTo("mirror-race"));
  e = played({"ssx3", "ssx3/course/MOUNTAIN", EventKind::Freeride});
  CHECK(e.courseId != "ssx3/course/MOUNTAIN" && e.kind == EventKind::Race && e.mirrored);
  // Whoever made the room changes it, and it stays so once they are gone from the settings.
  keeper.SetOwner(*host.AddressOf(a.Me()));
  t.Run(1.0, keep);
  PartyEvent wish = a.Event();
  wish.kind = EventKind::Slopestyle, wish.mirrored = false;
  a.Wish({.event = wish});
  t.Run(1.0, keep);
  CHECK(a.Room().Votes() && a.Event().kind == EventKind::Slopestyle && !a.Event().mirrored);
  for (const char* map : {"ssx3/course/ARA1", "tricky/course/gari"}) {
    e = played({"ssx3", map, EventKind::Race});
    CHECK(e.courseId == map && e.kind == EventKind::Slopestyle && !e.mirrored);
  }
}

SSX_TEST(LatecomersWatchInRooms) {
  Together t(3);
  Party &host = *t.all[0], &a = *t.all[1], &b = *t.all[2];
  room::Keeper keeper(host, {.game = "ssx3", .most = 6}, 5);
  const auto keep = [&](size_t i, Party& p) {
    if (i == 0) keeper.Update(t.net.now + t.ahead[0]);
    else if (p.Racing() && p.Clock()) p.SendRider(SomeRider(static_cast<float>(*p.Clock()) * 20.0f, 0.0f), *p.Clock(), 500.0f);
  };
  t.Run(2.0, keep);
  for (Party* p : {&a, &b}) p->SetPlays({"ssx3"}), p->SetMine("game/rider/x", {}, true, true);
  t.Run(8.0, keep);
  for (Party* p : {&a, &b}) p->Loaded(0.0);
  t.Run(3.0, keep);
  CHECK(a.Racing() && b.Racing() && a.Clock());
  a.Finish(*a.Clock(), 0);
  t.Run(1.0, keep);
  // The room rides nowhere, so all they hear of is players they were only just told of.
  t.ahead.push_back(77.0);
  t.all.push_back(Party::Join(std::make_unique<FakeTransport>(t.net, u16{103}), {1, 100}, "Late", "v1"));
  Party& late = *t.all[3];
  t.Run(3.0, keep);
  CHECK(late.RaceOn() && !late.Racing() && late.CanLookOn());
  late.LookOn();
  t.Run(3.0, keep);
  CHECK(late.LooksOn() && late.Clock() && std::abs(*late.Clock() - *a.Clock()) < 0.1 && late.RiderOf(a.Me()) && late.RiderOf(b.Me()));
  CHECK(a.EndsAt() && late.EndsAt() && std::abs(*late.EndsAt() - *a.EndsAt()) < 0.01);  // who was through before they came
}

SSX_TEST(ChatIsFiltered) {
  const auto same = [](std::string_view text) {
    const std::string out = FilterChat(text);
    if (out != text) std::printf("  '%.*s' became '%s'\n", static_cast<int>(text.size()), text.data(), out.c_str());
    return out == text;
  };
  const auto stars = [](std::string_view text) {
    const std::string out = FilterChat(text);
    const bool all = !out.empty() && out.find_first_not_of("* !.+") == std::string::npos;
    if (!all) std::printf("  '%.*s' became '%s'\n", static_cast<int>(text.size()), text.data(), out.c_str());
    return all;
  };
  for (const char* fine : {"Hello there, ready?", "gg wp! 1080 then 540 720 900 off the rail", "I got 1,234,567 and 2,345,678 points", "2:15.97 vs 1:50.22, close", "Scunthorpe is a classic assessment", "this hit was hit hard",
                           "Snow Jam, Tokyo Megaplex, Merqury City or Pipedream?", "Psymon Kaori Moby Eddie Zoe Elise Mac JP Griff Allegra Viggo Nate Brodi Marisol Luther Seeiah Hiro Jurgen Marty", "tail grab, mute, method, stalefish",
                           "so.me too... ok", "raccoon cocktail grape spicy therapist document cumin peacock", "Grüße aus Köln", "привет, как дела?", "日本語", "I don't know", "50% off :)", "a b or c?"}) CHECK(same(fine));
  for (const char* bad : {"shit", "SHIT!", "sh1t", "$h!t", "s.h.i.t", "s h i t", "shiiiit", "sh*t", "bullshit", "sh-it", "s hit", "ass", "a55", "\xD1\x95hit", "sh\xC3\xAEt", "s\xCC\xB6h\xCC\xB6i\xCC\xB6t", "\xEF\xBD\x93\xEF\xBD\x88\xEF\xBD\x89\xEF\xBD\x94",
                          "kill yourself", "www.example.com", "https://example.com/a", "example.gg/abc", "someone@example.com", "192.168.1.20", "10.0.0.1:27020", "040 123 4567 89", "+491234567890"}) CHECK(stars(bad));
  CHECK(FilterChat("oh shit, see example.com now") == "oh ****, see *********** now");
  CHECK(FilterChat("  a\n b\t\x01  c  ") == "a b c" && FilterChat("   ").empty() && FilterChat("\xFF\xFE").empty());
  // Whatever arrives, it ends with valid text of that length, which stays as it is.
  std::mt19937 random(5);
  for (int i = 0; i < 3000; ++i) {
    std::string text;
    for (size_t n = random() % 500; n > 0; --n) text += static_cast<char>(i % 2 ? random() : "shitaf *.-@1!$0uckn"[random() % 19]);
    const std::string once = FilterChat(text);
    CHECK(once.size() <= kChatMaxBytes && FilterChat(once) == once);
  }
}

SSX_TEST(PartiesChat) {
  Together t(3);
  t.Run(3.0);
  CHECK(!t.all[1]->Say("   ") && t.all[1]->Say("hello, what the shit") && t.all[0]->Say("hi"));
  t.Run(2.0);
  for (const auto& p : t.all) {
    CHECK(p->Chat().size() == 2);
    if (p->Chat().size() != 2) return;
    const bool first = p->Chat()[0].from == t.all[1]->Me();
    const Party::Line& said = p->Chat()[first ? 0 : 1];
    CHECK(said.from == t.all[1]->Me() && said.name == t.all[1]->Find(t.all[1]->Me())->name && said.text == "hello, what the ****");
  }
  // Not everything at once, and later again.
  int went = 0;
  for (int i = 0; i < 20; ++i) went += t.all[2]->Say("again");
  CHECK(went == 5 && !t.all[2]->CanSay());
  t.Run(11.0);
  CHECK(t.all[2]->Say("and on") && t.all[0]->Chat().size() == 7);

  // A host that has it off passes on nothing, not even to one player alone (which only a changed game does), and not later.
  // Everything else goes on.
  Together off(3);
  net::Session changed = net::Session::Join(std::make_unique<FakeTransport>(off.net, u16{120}), {1, 100}, {"Changed", "v1"});
  const auto withIt = [&](size_t i, Party&) {
    if (i == 0) changed.Update(off.net.now);
    for (net::SessionEvent event; i == 0 && changed.Poll(event);) {}
  };
  const auto whisper = [&](std::string_view text) {
    std::vector<u8> out;
    net::Writer w(out);
    w.U8(19);  // kChat
    w.Text(text);
    CHECK(changed.Send(off.all[2]->Me(), out, net::Session::Delivery::Reliable) && changed.Send(off.all[2]->Me(), out, net::Session::Delivery::Latest));
  };
  off.Run(4.0, withIt);
  whisper("one");
  off.Run(2.0, withIt);
  CHECK(off.all[2]->Chat().size() >= 1 && off.all[1]->Chat().empty());
  const size_t before = off.all[2]->Chat().size();
  off.all[0]->SetChatPasses(false);
  CHECK(off.all[1]->Say("two") && !off.all[0]->Say("three"));  // they haven't heard of it yet
  whisper("four");
  off.all[1]->SendNote(off.all[2]->Me(), std::array<u8, 2>{1, 2});
  off.Run(2.0, withIt);
  CHECK(off.all[2]->Chat().size() == before && off.all[0]->Chat().empty() && off.all[2]->TakeNotes().size() == 1);
  CHECK(!off.all[1]->ChatPasses() && off.all[1]->Room().chat && !off.all[1]->CanSay() && !off.all[1]->Say("four and a half"));
  off.all[0]->SetChatPasses(true);
  off.Run(2.0, withIt);
  CHECK(off.all[2]->Chat().size() == before && off.all[1]->Say("five"));
  off.Run(2.0, withIt);
  CHECK(off.all[2]->Chat().size() == before + 1 && off.all[2]->Chat().back().text == "five" && off.all[0]->Chat().size() == 1);

  // The room's own switch, which everybody is told of: nobody can say anything, whatever a changed game sends.
  off.all[0]->SetRoom({.chat = false});
  off.Run(2.0, withIt);
  CHECK(!off.all[1]->Room().chat && !off.all[1]->CanSay() && !off.all[1]->Say("six") && !off.all[0]->Say("seven"));
  whisper("eight");
  off.Run(2.0, withIt);
  CHECK(off.all[2]->Chat().size() == before + 1 && off.all[0]->Chat().size() == 1);
  off.all[0]->SetRoom({});
  off.Run(15.0, withIt);
  CHECK(off.all[1]->Say("nine"));

  // Through the server's relay the others hear of each one's slot there, to report what they wrote. Never of an address.
  Together relay(3, 0);
  relay.Run(4.0);
  CHECK(relay.all[1]->Find(relay.all[2]->Me())->slot == 101 && relay.all[2]->Find(relay.all[1]->Me())->slot == 100);
  relay.all[1]->SetOnlyRead({101});  // a guest there
  const size_t had = relay.all[1]->Chat().size();
  CHECK(relay.all[2]->Say("I shouldn't") && relay.all[0]->Say("I may"));
  relay.Run(1.0);
  CHECK(relay.all[1]->Chat().size() == had + 1);
  CHECK(t.all[1]->Find(t.all[2]->Me())->slot == -1 && t.all[0]->Find(t.all[2]->Me())->slot == -1);
}
