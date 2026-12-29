#include "paint_icons.h"

#include <cmath>
#include <initializer_list>

namespace ssx::launcher::detail {
namespace {
constexpr float kThick = 2.0f, kPi = 3.14159265f;
}

void DrawPaintIcon(render::Canvas& canvas, PaintIcon icon, Vec2 centre, float size, Color colour) {
  // Drawn on a square of 24 by 24, y down.
  const float k = size / 24.0f;
  const auto at = [&](Vec2 p) { return Vec2(centre.x + (p.x - 12.0f) * k, centre.y + (p.y - 12.0f) * k); };
  const auto line = [&](std::initializer_list<Vec2> points, bool closed = false, float thick = kThick) {
    const Vec2* before = closed ? points.end() - 1 : nullptr;
    for (const Vec2& p : points) {
      if (before) canvas.DrawLine(at(*before), at(p), thick * k, colour);
      before = &p;
    }
  };
  const auto arc = [&](Vec2 middle, float radius, float from, float to) {  // degrees, clockwise from the right
    constexpr int kParts = 14;
    const auto on = [&](int i) {
      const float a = (from + (to - from) * static_cast<float>(i) / kParts) * kPi / 180.0f;
      return Vec2(middle.x + std::cos(a) * radius, middle.y + std::sin(a) * radius);
    };
    for (int i = 0; i < kParts; ++i) canvas.DrawLine(at(on(i)), at(on(i + 1)), kThick * k, colour);
  };
  const auto dot = [&](Vec2 p, float radius) { canvas.FillCircle(at(p), radius * k, colour); };

  switch (icon) {
    case PaintIcon::Brush:
      line({{20, 4}, {12.5f, 11.5f}}, false, 3.6f);
      dot({8, 16}, 4.2f);
      line({{7, 18.5f}, {3.5f, 20.2f}}, false, 3.2f);
      break;
    case PaintIcon::Eraser:
      line({{8, 20}, {3, 15}, {13.5f, 4.5f}, {20.5f, 11.5f}, {12, 20}}, true);
      line({{8.5f, 9.5f}, {15.5f, 16.5f}});
      line({{8, 20}, {21, 20}});
      break;
    case PaintIcon::Blend:
      arc({8.5f, 12}, 6, 0, 180), arc({8.5f, 12}, 6, 180, 360);
      arc({15.5f, 12}, 6, 0, 180), arc({15.5f, 12}, 6, 180, 360);
      line({{12, 8.2f}, {12, 15.8f}}, false, 3.4f);
      break;
    case PaintIcon::Fill:
      line({{10, 4}, {18, 12}, {10.5f, 19.5f}, {2.5f, 11.5f}}, true);
      line({{3, 12}, {17.5f, 12}});
      line({{10, 4}, {7.5f, 1.8f}});
      line({{20.8f, 15}, {20.8f, 18}});
      dot({20.8f, 18.8f}, 2.0f);
      break;
    case PaintIcon::Pick:
      line({{12, 8.5f}, {4.5f, 16}, {3.5f, 20.5f}, {8, 19.5f}, {15.5f, 12}});
      line({{10.5f, 7}, {17, 13.5f}}, false, 2.6f);
      line({{15.5f, 8.5f}, {19, 5}}, false, 5.0f);
      break;
    case PaintIcon::Undo:
      line({{9, 4}, {4, 9}, {9, 14}});
      line({{4, 9}, {14, 9}});
      arc({14, 14.5f}, 5.5f, -90, 90);
      line({{14, 20}, {8, 20}});
      break;
    case PaintIcon::Redo:
      line({{15, 4}, {20, 9}, {15, 14}});
      line({{20, 9}, {10, 9}});
      arc({10, 14.5f}, 5.5f, 90, 270);
      line({{10, 20}, {16, 20}});
      break;
    case PaintIcon::ShowAll:
      line({{3, 8}, {3, 3}, {8, 3}});
      line({{16, 3}, {21, 3}, {21, 8}});
      line({{21, 16}, {21, 21}, {16, 21}});
      line({{8, 21}, {3, 21}, {3, 16}});
      line({{8, 8}, {16, 8}, {16, 16}, {8, 16}}, true);
      break;
    case PaintIcon::Larger:
      line({{3, 13}, {11, 13}, {11, 21}, {3, 21}}, true);
      line({{3, 8}, {3, 3}, {8, 3}});
      line({{16, 21}, {21, 21}, {21, 16}});
      line({{14, 10}, {21, 3}});
      line({{14.5f, 3}, {21, 3}, {21, 9.5f}});
      break;
    case PaintIcon::Open:
      line({{3, 19.5f}, {3, 5}, {9, 5}, {11.5f, 8}, {21, 8}, {21, 19.5f}}, true);
      break;
    case PaintIcon::Export:
      line({{4, 14}, {4, 20.5f}, {20, 20.5f}, {20, 14}});
      line({{12, 15}, {12, 3.5f}});
      line({{7, 8.5f}, {12, 3.5f}, {17, 8.5f}});
      break;
    case PaintIcon::Save:
      line({{4, 4}, {16, 4}, {20, 8}, {20, 20}, {4, 20}}, true);
      line({{8, 4}, {8, 9}, {15, 9}, {15, 4}});
      line({{7.5f, 20}, {7.5f, 14}, {16.5f, 14}, {16.5f, 20}});
      break;
    case PaintIcon::Add:
      line({{12, 4}, {12, 20}});
      line({{4, 12}, {20, 12}});
      break;
    case PaintIcon::Up:
      line({{12, 20}, {12, 4}});
      line({{6, 10}, {12, 4}, {18, 10}});
      break;
    case PaintIcon::Down:
      line({{12, 4}, {12, 20}});
      line({{6, 14}, {12, 20}, {18, 14}});
      break;
    case PaintIcon::Merge:
      line({{4, 4}, {20, 4}});
      line({{12, 4}, {12, 15}});
      line({{7.5f, 10.5f}, {12, 15}, {16.5f, 10.5f}});
      line({{4, 20}, {20, 20}}, false, 3.4f);
      break;
    case PaintIcon::Remove:
      line({{3.5f, 7}, {20.5f, 7}});
      line({{9, 7}, {9, 3.5f}, {15, 3.5f}, {15, 7}});
      line({{5.5f, 7}, {6.5f, 20.5f}, {17.5f, 20.5f}, {18.5f, 7}});
      line({{10, 11}, {10, 16.5f}});
      line({{14, 11}, {14, 16.5f}});
      break;
    case PaintIcon::Shown:
    case PaintIcon::Hidden:
      arc({12, 18.5f}, 11.9f, 213, 327);
      arc({12, 5.5f}, 11.9f, 33, 147);
      dot({12, 12}, 3.2f);
      if (icon == PaintIcon::Hidden) line({{4, 20}, {20, 4}});
      break;
    case PaintIcon::Transform:
      line({{5, 5}, {19, 5}, {19, 19}, {5, 19}}, true);
      for (const Vec2 p : {Vec2(5, 5), Vec2(19, 5), Vec2(19, 19), Vec2(5, 19)}) canvas.FillRect(Rect(centre.x + (p.x - 15.0f) * k, centre.y + (p.y - 15.0f) * k, 6 * k, 6 * k), colour);
      break;
    case PaintIcon::FlipAcross:
      line({{12, 3}, {12, 21}});
      line({{8.5f, 6}, {8.5f, 18}, {2.5f, 18}}, true);
      line({{15.5f, 6}, {15.5f, 18}, {21.5f, 18}}, true);
      break;
    case PaintIcon::FlipDown:
      line({{3, 12}, {21, 12}});
      line({{6, 8.5f}, {18, 8.5f}, {18, 2.5f}}, true);
      line({{6, 15.5f}, {18, 15.5f}, {18, 21.5f}}, true);
      break;
    case PaintIcon::TurnRight:
      line({{3, 12}, {12, 12}, {12, 21}, {3, 21}}, true);
      arc({12, 12}, 7.5f, -100, 0);
      line({{15.5f, 9.5f}, {19.5f, 13.5f}, {22.5f, 9}});
      break;
    case PaintIcon::Reset:
      arc({12, 12.5f}, 7.5f, -140, 150);
      line({{5.5f, 3}, {5.8f, 8.2f}, {11, 8}});
      break;
    case PaintIcon::Next:
      line({{9, 5}, {16, 12}, {9, 19}});
      break;
  }
}

}  // namespace ssx::launcher::detail
