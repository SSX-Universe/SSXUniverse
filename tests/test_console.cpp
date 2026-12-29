#include <string>
#include <vector>

#include "../app/src/console.h"
#include "../app/src/idle_watch.h"
#include "test_framework.h"

using namespace ssx;
using platform::Key;

SSX_TEST(ConsoleTakesTypedCommands) {
  app::Console console;
  std::vector<std::vector<std::string>> ran;
  console.AddCommand({"try", "", [&](const std::vector<std::string>& words) { ran.push_back(words); }});
  const auto press = [&](Key key) {
    platform::Event e;
    e.type = platform::EventType::KeyDown, e.key = key;
    return console.TakeEvent(e, false);
  };
  const auto type = [&](const char* text) {
    platform::Event e;
    e.type = platform::EventType::TextInput, e.text = text;
    return console.TakeEvent(e, false);
  };

  CHECK(!press(Key::A));  // hidden, it leaves everything to the game
  CHECK(!type("a"));
  CHECK(press(Key::Backquote));
  CHECK(type("`"));  // what that key writes isn't typed
  CHECK(!press(Key::F1));

  CHECK(press(Key::T) && type("TRY  one tw\xC3\xB6x"));  // names go in any letters
  press(Key::Left), press(Key::Left), press(Key::Backspace), type("o"), press(Key::Right), press(Key::Backspace);
  type("!"), press(Key::Enter);
  CHECK_EQ(ran.size(), size_t{1});
  CHECK((ran.at(0) == std::vector<std::string>{"one", "to!x"}));
  press(Key::Enter);  // nothing typed
  type("nonsense"), press(Key::Enter);
  press(Key::Up), press(Key::Up), press(Key::Enter);
  CHECK_EQ(ran.size(), size_t{2});
  press(Key::Escape);
  CHECK(!console.Shown());

  // One whose words are nobody else's business gets them as typed, and they are marked for the log file to leave out.
  std::string got;
  console.AddCommand({.name = "tell", .about = "", .run = {}, .alone = [&](const std::string& rest) { got = rest, console.Say("done"); }});
  console.Run("  Tell  kick \"Mac  Fraser\"");
  CHECK_EQ(got, std::string("kick \"Mac  Fraser\""));
  CHECK(console.Lines().size() >= 2 && console.Lines().back().here && console.Lines()[console.Lines().size() - 2].here);
}

SSX_TEST(WhoHasGoneAwayLeaves) {
  app::IdleWatch idle;
  const platform::Event press{.type = platform::EventType::KeyDown}, release{.type = platform::EventType::KeyUp};
  const platform::Event drift{.type = platform::EventType::GamepadAxisMotion, .axisValue = 0.1f};
  idle.Touch(0.0);
  double now = 0.0;
  const auto pass = [&](double seconds, bool counts = true, bool mayGo = true) {
    for (; seconds > 0.0; seconds -= 1.0) idle.Update(now += 1.0, counts, mayGo), idle.OnEvent(drift, now);
  };
  pass(539.0);
  CHECK(!idle.Warned());
  pass(100.0, false);  // while it loads
  CHECK(!idle.Warned());
  pass(2.0);
  CHECK(idle.Warned() && !idle.Leaves());
  CHECK(idle.OnEvent(press, now) && !idle.Warned());  // takes it back, and presses nothing else
  CHECK(idle.OnEvent(press, now + 0.1) && !idle.OnEvent(release, now + 0.1));
  now += 1.0;
  CHECK(!idle.OnEvent(press, now));
  pass(2000.0, true, false);  // where nobody has to leave
  CHECK(idle.Away() && !idle.Warned() && !idle.Leaves());
  pass(59.0);  // and once they may, there is the whole warning first
  CHECK(idle.Warned() && !idle.Leaves());
  pass(3.0);
  CHECK(idle.Leaves());
}
