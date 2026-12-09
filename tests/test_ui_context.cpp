#include "ssx/ui/context.h"
#include "test_framework.h"

using namespace ssx;
using namespace ssx::ui;

namespace {

constexpr float kDt = 1.0f / 60.0f;
const Rect kRect1(0, 0, 100, 50);
const Rect kRect2(0, 60, 100, 50);

// Runs one frame registering two stacked widgets, returns their interactions.
struct TwoWidgets {
  Interaction a;
  Interaction b;
};
TwoWidgets Frame(Context& ctx, const InputFrame& in) {
  ctx.BeginFrame(in, {1920, 1080}, 1.0f, kDt);
  TwoWidgets out;
  out.a = ctx.Interact(1, kRect1);
  out.b = ctx.Interact(2, kRect2);
  ctx.EndFrame();
  return out;
}

}  // namespace

SSX_TEST(FindNeighborInAColumn) {
  const std::vector<Focusable> items = {{1, Rect(0, 0, 100, 50)}, {2, Rect(0, 60, 100, 50)}, {3, Rect(0, 120, 100, 50)}};
  CHECK_EQ(FindNeighbor(items, 1, NavDirection::Down), 2u);
  CHECK_EQ(FindNeighbor(items, 2, NavDirection::Down), 3u);
  CHECK_EQ(FindNeighbor(items, 3, NavDirection::Up), 2u);
  CHECK_EQ(FindNeighbor(items, 1, NavDirection::Up), kNoWidget);
  CHECK_EQ(FindNeighbor(items, 2, NavDirection::Left), kNoWidget);
  CHECK_EQ(FindNeighbor(items, 99, NavDirection::Down), kNoWidget);
}

SSX_TEST(FindNeighborPrefersTheAlignedCandidate) {
  const std::vector<Focusable> items = {{1, Rect(0, 0, 100, 50)}, {2, Rect(400, 0, 100, 50)}, {3, Rect(400, 600, 100, 50)}};
  CHECK_EQ(FindNeighbor(items, 1, NavDirection::Right), 2u);
}

SSX_TEST(FindNeighborIgnoresWidgetsOutsideTheCone) {
  // B is above A but far off to the side: Up must not jump to it.
  const std::vector<Focusable> items = {{1, Rect(0, 100, 100, 50)}, {2, Rect(1500, 0, 100, 50)}};
  CHECK_EQ(FindNeighbor(items, 1, NavDirection::Up), kNoWidget);
  CHECK_EQ(FindNeighbor(items, 1, NavDirection::Right), 2u);
}

SSX_TEST(HashIdIsStableAndNeverZero) {
  CHECK_EQ(HashId("play"), HashId("play"));
  CHECK(HashId("play") != HashId("settings"));
  CHECK(HashId("row", 1) != HashId("row", 2));
  CHECK(HashId("") != kNoWidget);
}

SSX_TEST(DefaultFocusIsAppliedOnFirstFrame) {
  Context ctx;
  ctx.SetDefaultFocus(2);
  const TwoWidgets r = Frame(ctx, {});
  CHECK(!r.a.focused);
  CHECK(r.b.focused);
}

SSX_TEST(NavigationMovesFocusAndSwitchesToNavMode) {
  Context ctx;
  ctx.SetDefaultFocus(1);
  Frame(ctx, {});
  CHECK(!ctx.UsingNav());

  InputFrame down;
  down.navDown = true;
  const TwoWidgets r = Frame(ctx, down);
  CHECK(ctx.UsingNav());
  CHECK(!r.a.focused);
  CHECK(r.b.focused);

  InputFrame up;
  up.navUp = true;
  const TwoWidgets r2 = Frame(ctx, up);
  CHECK(r2.a.focused);
}

SSX_TEST(AcceptClicksTheFocusedWidget) {
  Context ctx;
  ctx.SetDefaultFocus(1);
  Frame(ctx, {});
  InputFrame accept;
  accept.navAccept = true;
  const TwoWidgets r = Frame(ctx, accept);
  CHECK(r.a.clicked);
  CHECK(!r.b.clicked);
}

SSX_TEST(MouseClickFiresOnReleaseOverTheWidget) {
  Context ctx;
  Frame(ctx, {});

  InputFrame press;
  press.mousePos = {10, 70};  // inside rect 2
  press.mouseMoved = true;
  press.mousePressed = true;
  press.mouseDown = true;
  const TwoWidgets down = Frame(ctx, press);
  CHECK(down.b.hovered);
  CHECK(down.b.held);
  CHECK(!down.b.clicked);

  InputFrame release;
  release.mousePos = {10, 70};
  release.mouseReleased = true;
  const TwoWidgets up = Frame(ctx, release);
  CHECK(up.b.clicked);
  CHECK(!up.a.clicked);
}

SSX_TEST(ReleasingElsewhereDoesNotClick) {
  Context ctx;
  Frame(ctx, {});
  InputFrame press;
  press.mousePos = {10, 70};
  press.mouseMoved = true;
  press.mousePressed = true;
  press.mouseDown = true;
  Frame(ctx, press);

  InputFrame release;
  release.mousePos = {500, 500};  // outside every widget
  release.mouseReleased = true;
  const TwoWidgets up = Frame(ctx, release);
  CHECK(!up.a.clicked);
  CHECK(!up.b.clicked);
}

SSX_TEST(CaptureHorizontalKeepsFocusAndReportsLeftRight) {
  Context ctx;
  ctx.SetDefaultFocus(1);
  auto frame = [&](const InputFrame& in) {
    ctx.BeginFrame(in, {1920, 1080}, 1.0f, kDt);
    const Interaction slider = ctx.Interact(1, Rect(0, 0, 100, 50), InteractFlags::CaptureHorizontal);
    ctx.Interact(2, Rect(300, 0, 100, 50));
    ctx.EndFrame();
    return slider;
  };
  frame({});
  InputFrame right;
  right.navRight = true;
  const Interaction r = frame(right);
  CHECK(r.focused);
  CHECK(r.navRight);
  CHECK(!r.navLeft);
  CHECK_EQ(ctx.FocusedId(), 1u);
}

SSX_TEST(WidgetsWithoutCaptureStillMoveFocusSideways) {
  Context ctx;
  ctx.SetDefaultFocus(1);
  auto frame = [&](const InputFrame& in) {
    ctx.BeginFrame(in, {1920, 1080}, 1.0f, kDt);
    const Interaction a = ctx.Interact(1, Rect(0, 0, 100, 50));
    ctx.Interact(2, Rect(300, 0, 100, 50));
    ctx.EndFrame();
    return a;
  };
  frame({});
  InputFrame right;
  right.navRight = true;
  const Interaction a = frame(right);
  CHECK(!a.navRight);
  CHECK_EQ(ctx.FocusedId(), 2u);
}

SSX_TEST(KeyCaptureWithholdsNavigationButKeepsRawInput) {
  Context ctx;
  ctx.SetDefaultFocus(1);
  Frame(ctx, {});
  ctx.SetKeyCapture(true);
  InputFrame down;
  down.navDown = true;
  down.navAccept = true;
  down.keyPressed = platform::Key::W;
  const TwoWidgets r = Frame(ctx, down);
  CHECK(r.a.focused);    // focus did not move
  CHECK(!r.a.clicked);   // accept withheld
  CHECK(ctx.RawInput().navDown);
  CHECK(ctx.RawInput().keyPressed == platform::Key::W);
  ctx.SetKeyCapture(false);
  const TwoWidgets r2 = Frame(ctx, down);
  CHECK(r2.b.focused);
}

SSX_TEST(NavLinksOverrideSpatialNavigation) {
  Context ctx;
  ctx.SetDefaultFocus(1);
  auto frame = [&](const InputFrame& in) {
    ctx.BeginFrame(in, {1920, 1080}, 1.0f, kDt);
    ctx.Interact(1, Rect(900, 400, 100, 50));   // centre
    ctx.Interact(2, Rect(50, 1000, 100, 50));   // far bottom-left: outside the Down cone
    ctx.LinkNav(1, NavDirection::Down, 2);
    ctx.EndFrame();
  };
  frame({});
  InputFrame down;
  down.navDown = true;
  frame(down);
  CHECK_EQ(ctx.FocusedId(), 2u);
}

SSX_TEST(AnimateStartsAtTargetThenConverges) {
  Context ctx;
  ctx.BeginFrame({}, {100, 100}, 1.0f, kDt);
  CHECK_EQ(ctx.Animate(7, 0.0f), 0.0f);  // first sight: no fade-in from nowhere
  float v = 0.0f;
  for (int i = 0; i < 120; ++i) v = ctx.Animate(7, 1.0f);
  CHECK(v > 0.99f);
  CHECK(v <= 1.0f);
}
