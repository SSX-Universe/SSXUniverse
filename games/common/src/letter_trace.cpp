#include "ssx/games/common/letter_trace.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace ssx::games::common {
namespace {

struct P {
  float x = 0.0f, y = 0.0f;
};
P operator+(P a, P b) { return {a.x + b.x, a.y + b.y}; }
P operator-(P a, P b) { return {a.x - b.x, a.y - b.y}; }
P operator*(P a, float s) { return {a.x * s, a.y * s}; }
float Length(P a) { return std::hypot(a.x, a.y); }
P At(const OutlineCorner& c) { return {c.x, c.y}; }

// Sums over a row of `area` give how much of each pixel lies to the right of the lines added so far, with their sign.
struct Raster {
  int width, height;
  std::vector<float> area;
  Raster(int w, int h) : width(w), height(h), area(static_cast<size_t>(w + 2) * h, 0.0f) {}

  void Line(P a, P b, float sign) {
    if (a.y == b.y) return;
    if (a.y > b.y) std::swap(a, b), sign = -sign;
    const float slope = (b.x - a.x) / (b.y - a.y);
    if (a.y < 0.0f) a = {a.x - a.y * slope, 0.0f};
    const float end = std::min(b.y, static_cast<float>(height));
    float x = a.x, y = a.y;
    for (int row = static_cast<int>(y); y < end && row < height; ++row) {
      const float y1 = std::min(end, static_cast<float>(row + 1)), dy = y1 - y, x1 = x + slope * dy;
      Row(&area[static_cast<size_t>(row) * (width + 2)], std::clamp(std::min(x, x1), 0.0f, static_cast<float>(width)),
          std::clamp(std::max(x, x1), 0.0f, static_cast<float>(width)), dy * sign);
      x = x1;
      y = y1;
    }
  }

private:
  // A line within one row, `dy` high, from x0 to x1.
  static void Row(float* row, float x0, float x1, float dy) {
    const int first = static_cast<int>(x0), last = static_cast<int>(std::ceil(x1));
    if (last <= first + 1) {
      const float mid = (x0 + x1) * 0.5f - static_cast<float>(first);
      row[first] += dy * (1.0f - mid);
      row[first + 1] += dy * mid;
      return;
    }
    const float per = dy / (x1 - x0);  // of the height for each pixel to the right
    float at = x0;
    for (int i = first; i < last; ++i) {
      const float to = std::min(x1, static_cast<float>(i + 1)), part = (to - at) * per, mid = (at + to) * 0.5f - static_cast<float>(i);
      row[i] += part * (1.0f - mid);
      row[i + 1] += part * mid;
      at = to;
    }
  }
};

// How far the arcs at both ends of a line reach along it: as they like, or all of it in proportion.
float Reach(float mine, float other, float length) { return mine <= 0.0f ? 0.0f : mine * std::min(1.0f, length / (mine + std::max(other, 0.0f))); }

CornerCurve Curve(const OutlineCorner& before, const OutlineCorner& c, const OutlineCorner& after) {
  const P v = At(c), in = At(before) - v, out = At(after) - v;
  const float inLength = Length(in), outLength = Length(out);
  if (c.round <= 0.0f || inLength < 1.0e-4f || outLength < 1.0e-4f) return {v.x, v.y, v.x, v.y, v.x, v.y, v.x, v.y};
  const P a = v + in * (Reach(c.round, before.round, inLength) / inLength), b = v + out * (Reach(c.round, after.round, outLength) / outLength);
  // As far towards the corner as the controls of two halves of a circle's arc are.
  const float turn = std::acos(std::clamp(-(in.x * out.x + in.y * out.y) / (inLength * outLength), -1.0f, 1.0f));
  const float t = turn < 0.01f ? 0.5f : std::tan(turn * 0.25f) / std::tan(std::min(turn, 3.1f) * 0.5f);
  const P c1 = a + (v - a) * t, c2 = b + (v - b) * t;
  return {a.x, a.y, c1.x, c1.y, c2.x, c2.y, b.x, b.y};
}

void Quadratic(Raster& r, P a, P c, P b, float sign, float scale) {
  const float bend = Length(a - c * 2.0f + b) * scale;
  const int steps = std::clamp(static_cast<int>(std::ceil(std::sqrt(bend * 4.0f))), 1, 24);
  P from = a;
  for (int i = 1; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps, u = 1.0f - t;
    const P to = i == steps ? b : a * (u * u) + c * (2.0f * u * t) + b * (t * t);
    r.Line(from * scale, to * scale, sign);
    from = to;
  }
}

// The corner, and the line from its curve to the next corner's.
void Draw(Raster& r, const CornerCurve& c, const CornerCurve& next, float sign, float scale) {
  const P a{c.ax, c.ay}, c1{c.c1x, c.c1y}, c2{c.c2x, c.c2y}, b{c.bx, c.by}, mid = (c1 + c2) * 0.5f;
  if (a.x != b.x || a.y != b.y) Quadratic(r, a, c1, mid, sign, scale), Quadratic(r, mid, c2, b, sign, scale);
  r.Line(b * scale, P{next.ax, next.ay} * scale, sign);
}

float CubicWeight(float t) {
  t = std::fabs(t);
  if (t < 1.0f) return 1.5f * t * t * t - 2.5f * t * t + 1.0f;
  if (t < 2.0f) return -0.5f * t * t * t + 2.5f * t * t - 4.0f * t + 2.0f;
  return 0.0f;
}

// Lines round everything above `level`, on a smooth enlargement of the picture.
std::vector<std::vector<P>> Contours(std::span<const float> coverage, int width, int height, float level) {
  constexpr int kFiner = 4;
  const int w = (width + 2) * kFiner, h = (height + 2) * kFiner;  // a clear pixel all round
  std::vector<float> field(static_cast<size_t>(w) * h);
  const auto pixel = [&](int x, int y) { return x < 0 || y < 0 || x >= width || y >= height ? 0.0f : coverage[static_cast<size_t>(y) * width + x]; };
  const auto place = [&](int i) { return (static_cast<float>(i) + 0.5f) / kFiner - 1.0f; };  // in the letter's pixels
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const float fx = place(x) - 0.5f, fy = place(y) - 0.5f;
      const int bx = static_cast<int>(std::floor(fx)), by = static_cast<int>(std::floor(fy));
      float sum = 0.0f;
      for (int j = -1; j <= 2; ++j) {
        for (int k = -1; k <= 2; ++k) sum += CubicWeight(fy - static_cast<float>(by + j)) * CubicWeight(fx - static_cast<float>(bx + k)) * pixel(bx + k, by + j);
      }
      field[static_cast<size_t>(y) * w + x] = x == 0 || y == 0 || x == w - 1 || y == h - 1 ? 0.0f : sum;
    }
  }
  // Marching squares. The lines' ends lie on edges between two samples: a number for each, sideways ones first.
  const auto value = [&](int x, int y) { return field[static_cast<size_t>(y) * w + x]; };
  const auto across = [&](int x, int y) { return y * w + x; };
  const auto down = [&](int x, int y) { return w * h + y * w + x; };
  const auto point = [&](int edge) {
    const bool vertical = edge >= w * h;
    const int i = vertical ? edge - w * h : edge, x = i % w, y = i / w;
    const float a = value(x, y), b = vertical ? value(x, y + 1) : value(x + 1, y), t = (level - a) / (b - a);
    return vertical ? P{place(x), place(y) + t / kFiner} : P{place(x) + t / kFiner, place(y)};
  };
  std::map<int, int> next;
  for (int y = 0; y + 1 < h; ++y) {
    for (int x = 0; x + 1 < w; ++x) {
      const bool in[4] = {value(x, y) > level, value(x + 1, y) > level, value(x + 1, y + 1) > level, value(x, y + 1) > level};
      const int edges[4] = {across(x, y), down(x + 1, y), across(x, y + 1), down(x, y)};  // edge i lies between corners i and i + 1
      // Each line goes from where the way round the square leaves the ink to where it enters it.
      int leaves[2], enters[2], out = 0, inward = 0;
      for (int i = 0; i < 4; ++i) {
        if (in[i] && !in[(i + 1) % 4]) leaves[out++] = i;
        if (!in[i] && in[(i + 1) % 4]) enters[inward++] = i;
      }
      if (out == 1) next[edges[leaves[0]]] = edges[enters[0]];
      if (out == 2) {
        const bool joined = (value(x, y) + value(x + 1, y) + value(x + 1, y + 1) + value(x, y + 1)) * 0.25f > level;
        for (int i = 0; i < 2; ++i) {
          const int to = (leaves[i] + (joined ? 1 : 3)) % 4;  // round a clear corner, or round one of ink
          next[edges[leaves[i]]] = edges[to];
        }
      }
    }
  }
  std::vector<std::vector<P>> found;
  while (!next.empty()) {
    std::vector<P> line;
    int at = next.begin()->first;
    for (auto it = next.find(at); it != next.end(); it = next.find(at)) {
      line.push_back(point(at));
      at = it->second;
      next.erase(it);
    }
    std::reverse(line.begin(), line.end());  // the way round that Raster adds ink for
    if (line.size() >= 3) found.push_back(std::move(line));
  }
  return found;
}

float Area(const std::vector<P>& line) {
  float sum = 0.0f;
  for (size_t i = 0; i < line.size(); ++i) {
    const P a = line[i], b = line[(i + 1) % line.size()];
    sum += a.x * b.y - b.x * a.y;
  }
  return sum * 0.5f;
}

// Keeps the points that the line can't do without (Ramer, Douglas and Peucker).
void Thin(const std::vector<P>& line, size_t from, size_t to, float tolerance, std::vector<bool>& keep) {
  const size_t n = line.size();
  const P a = line[from % n], d = line[to % n] - a;
  const float length = Length(d);
  float worst = tolerance;
  size_t at = 0;
  for (size_t i = from + 1; i < to; ++i) {
    const P e = line[i % n] - a;
    const float off = length > 1.0e-5f ? std::fabs(e.x * d.y - e.y * d.x) / length : Length(e);
    if (off > worst) worst = off, at = i;
  }
  if (at == 0) return;
  keep[at % n] = true;
  Thin(line, from, at, tolerance, keep);
  Thin(line, at, to, tolerance, keep);
}

Outline Thinned(const std::vector<P>& line, float tolerance) {
  size_t a = 0, b = 0;
  for (size_t i = 0; i < line.size(); ++i) if (line[i].x + line[i].y < line[a].x + line[a].y) a = i;
  for (size_t i = 0; i < line.size(); ++i) if (Length(line[i] - line[a]) > Length(line[b] - line[a])) b = i;
  if (a > b) std::swap(a, b);
  std::vector<bool> keep(line.size(), false);
  keep[a] = keep[b] = true;
  Thin(line, a, b, tolerance, keep);
  Thin(line, b, a + line.size(), tolerance, keep);
  Outline out;
  for (size_t i = 0; i < line.size(); ++i) if (keep[i]) out.push_back({line[i].x, line[i].y, 0.4f});
  return out;
}

// Solves the symmetric a * x = b in place; false if it can't be.
bool Solve(std::vector<double>& a, std::vector<double>& b, int n) {
  for (int i = 0; i < n; ++i) {
    for (int j = 0; j <= i; ++j) {
      double sum = a[i * n + j];
      for (int k = 0; k < j; ++k) sum -= a[i * n + k] * a[j * n + k];
      if (i == j) {
        if (sum <= 1.0e-12) return false;
        a[i * n + i] = std::sqrt(sum);
      } else {
        a[i * n + j] = sum / a[j * n + j];
      }
    }
  }
  for (int i = 0; i < n; ++i) {
    for (int k = 0; k < i; ++k) b[i] -= a[i * n + k] * b[k];
    b[i] /= a[i * n + i];
  }
  for (int i = n - 1; i >= 0; --i) {
    for (int k = i + 1; k < n; ++k) b[i] -= a[k * n + i] * b[k];
    b[i] /= a[i * n + i];
  }
  return true;
}

// What an outline's parts cost, in squared differences of coverage: a move that saves one may make the picture that much
// worse. Shapes that letters seldom have cost more: short slanted cuts, sharp corners where a line hardly turns, spikes.
constexpr float kCornerCost = 0.030f, kRoundCost = 0.010f, kOddCost = 0.050f, kSlantCost = 0.080f, kCutCost = 0.100f, kKinkCost = 0.060f,
                kAcuteCost = 0.080f, kSpikeCost = 0.300f;
constexpr float kSmallRound = 1.6f;  // up to here a round corner may be one of the font's square ones

class Fitter {
public:
  Fitter(std::span<const float> least, std::span<const float> most, int width, int height, const FontHabits& habits, float exact = 1.0f, float square = 1.0f)
      : least_(least), most_(most), width_(width), height_(height), habits_(habits), lean_(habits.lean), square_(square), raster_(width, height) {
    // The more exactly the pixels are known, the more they may say against the shapes that are likely, up to `exact`.
    float known = 0.0f;
    const size_t pixels = static_cast<size_t>(width) * height;
    for (size_t i = 0; i < pixels; ++i) known += most[i] - least[i];
    weight_ = std::clamp(0.1f * static_cast<float>(pixels) / std::max(known, 1.0e-3f), 1.0f, exact);
  }

  // Straightened: a font's upright lines keep their x.
  std::vector<Outline> outlines;
  Outline Straight(Outline o) const {
    for (OutlineCorner& c : o) c.x += lean_ * c.y;
    return o;
  }
  Outline Leaning(Outline o) const {
    for (OutlineCorner& c : o) c.x -= lean_ * c.y;
    return o;
  }

  // How far off the picture is, and how unlikely the shapes.
  float Score() const {
    float sum = Off(raster_, 0, height_);
    for (const Outline& o : outlines) sum += Cost(o);
    return sum;
  }

  // Whether an outline crosses itself or another one, which no letter's do.
  bool Crosses() const {
    std::vector<std::pair<P, P>> lines;
    for (const Outline& o : outlines) for (size_t i = 0; i < o.size(); ++i) lines.push_back({At(o[i]), At(o[(i + 1) % o.size()])});
    const auto side = [](P a, P b, P c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
    for (size_t i = 0; i < lines.size(); ++i) {
      for (size_t j = i + 1; j < lines.size(); ++j) {
        const auto& [a, b] = lines[i];
        const auto& [c, d] = lines[j];
        if (side(a, b, c) * side(a, b, d) < -1.0e-4f && side(c, d, a) * side(c, d, b) < -1.0e-4f) return true;
      }
    }
    return false;
  }

  // How far what was drawn is from being the same letter: up to 1 it is.
  float Wrong() const {
    float sum = 0.0f, worst = 0.0f;
    for (int y = 0; y < height_; ++y) {
      float cover = 0.0f;
      for (int x = 0; x < width_; ++x) {
        cover += raster_.area[static_cast<size_t>(y) * (width_ + 2) + x];
        const float d = std::fabs(Beyond(cover, static_cast<size_t>(y) * width_ + x));
        sum += d * d, worst = std::max(worst, d);
      }
    }
    return std::max(worst / 0.35f, sum / (0.0035f * static_cast<float>(width_ * height_)));
  }

  void Run() {
    Redraw();
    for (size_t o = 0; o < outlines.size(); ++o) Settle(o);
    for (size_t o = 0; o < outlines.size(); ++o) Straighten(o);
    for (int pass = 0; pass < 6; ++pass) {
      bool any = false;
      for (size_t o = 0; o < outlines.size(); ++o) any = Simplify(o) || any;
      Redraw();  // rounding errors gather otherwise
      for (size_t o = 0; o < outlines.size(); ++o) Settle(o);
      if (!any) break;
    }
  }

private:
  // Rows of pixels and what was drawn in them, to put back when a move turns out worse.
  struct Kept {
    Outline outline;
    std::vector<float> area;
  };

  void Redraw() {
    std::fill(raster_.area.begin(), raster_.area.end(), 0.0f);
    for (const Outline& o : outlines) Whole(raster_, o, 1.0f);
  }
  void Whole(Raster& r, const Outline& straight, float sign) const {
    const Outline o = Leaning(straight);
    std::vector<CornerCurve> curves(o.size());
    for (size_t i = 0; i < o.size(); ++i) curves[i] = CurveAt(o, i);
    for (size_t i = 0; i < o.size(); ++i) Draw(r, curves[i], curves[(i + 1) % o.size()], sign, 1.0f);
  }

  // By how much a pixel is wrong. What the letter's picture can't tell counts a little, to stay near the middle of it.
  float Miss(float cover, size_t at) const {
    const float middle = (least_[at] + most_[at]) * 0.5f, near = std::clamp(cover, least_[at], most_[at]);
    return (cover - near) + (near - middle) * kInside;
  }
  float Beyond(float cover, size_t at) const { return cover - std::clamp(cover, least_[at], most_[at]); }
  // How far the picture is off, squared, in some rows.
  float Off(const Raster& r, int top, int bottom) const {
    float sum = 0.0f;
    for (int y = top; y < bottom; ++y) {
      float cover = 0.0f;
      const float* row = &r.area[static_cast<size_t>(y) * (width_ + 2)];
      for (int x = 0; x < width_; ++x) {
        cover += row[x];
        const float d = Miss(cover, static_cast<size_t>(y) * width_ + x);
        // Ink that is missing or too much altogether counts for more than its square: letters have to stay the same letter.
        const float beyond = Beyond(cover, static_cast<size_t>(y) * width_ + x);
        sum += d * d + 4.0f * beyond * beyond * beyond * beyond;
      }
    }
    return sum * weight_;
  }
  float Cost(const Outline& o) const {
    float sum = 0.0f;
    for (size_t i = 0; i < o.size(); ++i) {
      const P in = At(o[i]) - At(o[(i + o.size() - 1) % o.size()]), out = At(o[(i + 1) % o.size()]) - At(o[i]);
      const float lengths = Length(in) * Length(out), cosine = lengths > 0.0f ? (in.x * out.x + in.y * out.y) / lengths : -1.0f;
      sum += kCornerCost;
      if (cosine < -0.9f) sum += kSpikeCost;
      if (cosine < -0.45f && o[i].round <= 0.0f) sum += kAcuteCost * std::min(1.0f, (-0.45f - cosine) * 4.0f);
      if (std::fabs(cosine) < 0.4f && habits_.round >= 0.0f && o[i].round < kSmallRound) {
        sum += kOddCost * std::min(1.0f, std::fabs(o[i].round - habits_.round) * 2.0f);
      } else if (o[i].round > 0.0f) {
        sum += kRoundCost * square_ + (cosine < 0.6f ? kOddCost * 0.6f * std::max(0.0f, 1.0f - o[i].round) : 0.0f);
      } else if (cosine > 0.6f) {
        sum += kKinkCost;
      }
      if (out.x != 0.0f && out.y != 0.0f) sum += kSlantCost + kCutCost * std::max(0.0f, 1.0f - Length(out) / 5.0f);
    }
    return sum;
  }
  float Total(const Outline& o) const { return Off(raster_, 0, height_) + Cost(o); }

  // Moves `count` corners from `first` on to where the picture fits best.
  void Fit(Outline& o, size_t first, size_t count, int rounds) {
    const size_t n = o.size();
    count = std::min(count, n);
    // Corners joined by a line that is level or upright keep it so: they share that coordinate.
    struct Param {
      std::vector<std::pair<size_t, int>> of;  // a corner and which of its three numbers
    };
    std::vector<Param> params;
    const auto free = [&](size_t i) { return (i + n - first) % n < count; };
    std::vector<int> owner(n * 3, -1);
    for (size_t k = 0; k < count; ++k) {
      const size_t i = (first + k) % n;
      for (int c = 0; c < 2; ++c) {
        if (owner[i * 3 + c] >= 0) continue;
        Param p;
        std::vector<size_t> open{i};
        bool held = false;
        owner[i * 3 + c] = static_cast<int>(params.size());
        while (!open.empty()) {
          const size_t at = open.back();
          open.pop_back();
          p.of.push_back({at, c});
          for (const size_t next : {(at + 1) % n, (at + n - 1) % n}) {
            if (next == at || (c ? o[next].y != o[at].y : o[next].x != o[at].x)) continue;
            if (!free(next)) {
              held = true;
            } else if (owner[next * 3 + c] < 0) {
              owner[next * 3 + c] = static_cast<int>(params.size());
              open.push_back(next);
            }
          }
        }
        if (held) p.of.clear();  // the other end stays where it is
        params.push_back(std::move(p));
      }
      if (o[i].round > 0.0f) params.push_back({{{i, 2}}});
    }
    std::erase_if(params, [](const Param& p) { return p.of.empty(); });
    const int m = static_cast<int>(params.size());
    if (m == 0) return;

    double damping = 1.0e-3;
    std::vector<std::vector<float>> slopes(m);
    std::vector<std::pair<int, int>> rows(m);
    for (int round = 0; round < rounds; ++round) {
      constexpr float kStep = 0.02f;
      float top = 1.0e9f, bottom = -1.0e9f;
      for (int p = 0; p < m; ++p) {
        Outline moved = o;
        for (const auto& [i, c] : params[p].of) Number(moved[i], c) += kStep;
        rows[p] = Difference(o, moved, params[p].of, 1.0f / kStep, slopes[p]);
        top = std::min(top, static_cast<float>(rows[p].first)), bottom = std::max(bottom, static_cast<float>(rows[p].second));
      }
      std::vector<double> a(static_cast<size_t>(m) * m, 0.0), b(m, 0.0);
      for (int p = 0; p < m; ++p) {
        for (int y = rows[p].first; y < rows[p].second; ++y) {
          float cover = 0.0f;
          const float* row = &raster_.area[static_cast<size_t>(y) * (width_ + 2)];
          const float* slope = &slopes[p][static_cast<size_t>(y - rows[p].first) * width_];
          for (int x = 0; x < width_; ++x) {
            cover += row[x];
            b[p] -= slope[x] * Miss(cover, static_cast<size_t>(y) * width_ + x);
          }
        }
        for (int q = 0; q <= p; ++q) {
          double sum = 0.0;
          for (int y = std::max(rows[p].first, rows[q].first); y < std::min(rows[p].second, rows[q].second); ++y) {
            const float* s = &slopes[p][static_cast<size_t>(y - rows[p].first) * width_];
            const float* t = &slopes[q][static_cast<size_t>(y - rows[q].first) * width_];
            for (int x = 0; x < width_; ++x) sum += s[x] * t[x];
          }
          a[p * m + q] = a[q * m + p] = sum;
        }
      }
      const float before = Off(raster_, 0, height_);
      bool better = false;
      float most = 0.0f;
      for (int attempt = 0; attempt < 5 && !better; ++attempt) {
        std::vector<double> lhs = a, step = b;
        for (int p = 0; p < m; ++p) lhs[p * m + p] = a[p * m + p] * (1.0 + damping) + 1.0e-3 + damping * 0.01;
        if (!Solve(lhs, step, m)) {
          damping = damping * 8.0 + 1.0e-3;
          continue;
        }
        Outline moved = o;
        most = 0.0f;
        for (int p = 0; p < m; ++p) {
          const float by = std::clamp(static_cast<float>(step[p]), -0.7f, 0.7f);
          most = std::max(most, std::fabs(by));
          for (const auto& [i, c] : params[p].of) {
            float& v = Number(moved[i], c);
            const float limit = c == 0 ? static_cast<float>(width_) + lean_ * static_cast<float>(height_) : c == 1 ? static_cast<float>(height_) : 40.0f;
            v = std::clamp(v + by, c == 2 ? 0.05f : 0.0f, limit);
          }
        }
        const std::vector<float> kept = raster_.area;
        Whole(raster_, o, -1.0f);
        Whole(raster_, moved, 1.0f);
        if (Off(raster_, 0, height_) < before) {
          better = true;
          o = std::move(moved);
          damping = std::max(damping * 0.3, 1.0e-6);
        } else {
          raster_.area = kept;
          damping = damping * 8.0 + 1.0e-3;
        }
      }
      if (!better || most < 0.004f) break;
    }
  }

  static bool Boxed(const Outline& o) {
    for (size_t i = 0; i < o.size(); ++i) {
      const P d = At(o[(i + 1) % o.size()]) - At(o[i]);
      if (d.x != 0.0f && d.y != 0.0f) return false;
    }
    return true;
  }
  static float& Number(OutlineCorner& c, int which) { return which == 0 ? c.x : which == 1 ? c.y : c.round; }

  // What moving some corners changes in the picture, times `scale`, and the rows it is in.
  std::pair<int, int> Difference(const Outline& from, const Outline& to, const std::vector<std::pair<size_t, int>>& moved, float scale,
                                 std::vector<float>& out) const {
    const size_t n = from.size();
    std::vector<bool> piece(n, false);  // the corner's curve and the line after it
    for (const auto& [i, c] : moved) {
      for (size_t k = 0; k < 4; ++k) piece[(i + n * 2 - 2 + k) % n] = true;
    }
    float top = 1.0e9f, bottom = -1.0e9f;
    for (size_t i = 0; i < n; ++i) {
      if (!piece[i]) continue;
      for (const Outline* o : {&from, &to}) {
        for (const size_t j : {i, (i + 1) % n, (i + n - 1) % n}) top = std::min(top, (*o)[j].y), bottom = std::max(bottom, (*o)[j].y);
      }
    }
    const int first = std::clamp(static_cast<int>(std::floor(top)), 0, height_), last = std::clamp(static_cast<int>(std::ceil(bottom)), first, height_);
    Raster r(width_, height_);
    const Outline a = Leaning(from), b = Leaning(to);
    for (size_t i = 0; i < n; ++i) {
      if (!piece[i]) continue;
      Draw(r, CurveAt(a, i), CurveAt(a, (i + 1) % n), -scale, 1.0f);
      Draw(r, CurveAt(b, i), CurveAt(b, (i + 1) % n), scale, 1.0f);
    }
    out.resize(static_cast<size_t>(last - first) * width_);
    for (int y = first; y < last; ++y) {
      float cover = 0.0f;
      for (int x = 0; x < width_; ++x) {
        cover += r.area[static_cast<size_t>(y) * (width_ + 2) + x];
        out[static_cast<size_t>(y - first) * width_ + x] = cover;
      }
    }
    return {first, last};
  }

  // All corners in turn, a few at a time.
  void Settle(size_t which) {
    Outline& o = outlines[which];
    constexpr size_t kAtOnce = 8;
    if (o.size() <= 14) {
      Fit(o, 0, o.size(), 12);
      return;
    }
    for (int pass = 0; pass < 2; ++pass) {
      for (size_t i = 0; i < o.size(); i += kAtOnce / 2) Fit(o, i, kAtOnce, 4);
    }
  }

  // Takes `other` in the outline's place, after fitting it from `first` on, if that is no worse all in all.
  bool Try(size_t which, Outline other, size_t first, size_t count) {
    if (other.size() < 3) return false;
    const std::vector<float> kept = raster_.area;
    const float before = Total(outlines[which]);
    Whole(raster_, outlines[which], -1.0f);
    Whole(raster_, other, 1.0f);
    if (Off(raster_, 0, height_) < before + 9.0f) {  // else nothing will help
      Fit(other, first % other.size(), count, 5);
      if (Total(other) < before) {
        outlines[which] = std::move(other);
        return true;
      }
    }
    raster_.area = kept;
    return false;
  }

  // Gives two neighbours, and whatever shares the coordinate with either already, the same x (0) or y (1).
  static void Align(Outline& o, size_t i, size_t next, int c) {
    const size_t n = o.size();
    const float middle = (Number(o[i], c) + Number(o[next], c)) * 0.5f, was[2] = {Number(o[i], c), Number(o[next], c)};
    for (size_t k = i, steps = 0; steps < n && Number(o[k], c) == was[0]; k = (k + n - 1) % n, ++steps) Number(o[k], c) = middle;
    for (size_t k = next, steps = 0; steps < n && Number(o[k], c) == was[1]; k = (k + 1) % n, ++steps) Number(o[k], c) = middle;
  }

  bool Straighten(size_t which) {
    bool any = false;
    for (size_t i = 0; i < outlines[which].size(); ++i) any = Straighten(which, i) || any;
    return any;
  }
  // The line from a corner to the next.
  bool Straighten(size_t which, size_t i) {
    bool any = false;
    const size_t n = outlines[which].size(), next = (i + 1) % n;
    // A line that is nearly level or upright is meant to be.
    const P line = At(outlines[which][next]) - At(outlines[which][i]);
    const float length = Length(line);
    for (int c = 0; c < 2; ++c) {
      const float off = std::fabs(c ? line.y : line.x);
      if (off == 0.0f || off > 1.2f || off > length * 0.35f) continue;
      Outline other = outlines[which];
      Align(other, i, next, c);
      if (Try(which, other, i + n - 1, 4)) {
        any = true;
        continue;
      }
      // A slanted cut across what are two round corners.
      for (const size_t end : {i, next}) other[end].round = std::max(other[end].round, std::min(length * 0.5f, 1.2f));
      any = Try(which, std::move(other), i + n - 1, 4) || any;
    }
    return any;
  }

  bool Simplify(size_t which) {
    bool any = false;
    // A plain box, such as most dots are.
    if (outlines[which].size() > 4 || !Boxed(outlines[which])) {
      float left = 1.0e9f, top = 1.0e9f, right = -1.0e9f, bottom = -1.0e9f, turns = 0.0f;
      for (size_t i = 0; i < outlines[which].size(); ++i) {
        const OutlineCorner& c = outlines[which][i], &d = outlines[which][(i + 1) % outlines[which].size()];
        left = std::min(left, c.x), right = std::max(right, c.x), top = std::min(top, c.y), bottom = std::max(bottom, c.y);
        turns += c.x * d.y - d.x * c.y;
      }
      for (const float round : {std::max(habits_.round, 0.0f), std::min(right - left, bottom - top) * 0.5f}) {
        Outline box{{left, top, round}, {right, top, round}, {right, bottom, round}, {left, bottom, round}};
        if (turns < 0.0f) std::reverse(box.begin(), box.end());
        any = Try(which, std::move(box), 0, 4) || any;
      }
    }
    for (size_t i = 0; i < outlines[which].size(); ++i) {
      const Outline& o = outlines[which];
      const size_t n = o.size(), next = (i + 1) % n, before = (i + n - 1) % n, after = (i + 2) % n;
      if (n > 3) {
        // The line between two corners goes: those beside it run on to where they meet.
        const P a = At(o[before]), b = At(o[i]), c = At(o[after]), d = At(o[next]), u = b - a, v = d - c, w = c - a;
        const float cross = u.x * v.y - u.y * v.x;
        if (std::fabs(cross) > 1.0e-3f * (Length(u) * Length(v) + 1.0e-3f)) {
          const P meet = a + u * ((w.x * v.y - w.y * v.x) / cross);
          const float away = std::max(Length(meet - b), Length(meet - d));
          if (away < 6.0f && meet.x > -0.5f && meet.y > -0.5f && meet.x < static_cast<float>(width_) + lean_ * static_cast<float>(height_) + 0.5f && meet.y < static_cast<float>(height_) + 0.5f) {
            Outline other = o;
            other[i] = {std::max(meet.x, 0.0f), std::clamp(meet.y, 0.0f, static_cast<float>(height_)), std::max(away, 0.1f)};
            other.erase(other.begin() + static_cast<std::ptrdiff_t>(next));
            const size_t at = next < i ? i - 1 : i, m = other.size();
            if (Try(which, std::move(other), at + m - 1, 3)) {
              any = true;
              continue;
            }
          }
        }
        // A small step in a line goes, with both its corners.
        if (n > 5 && Length(d - b) < 2.5f) {
          Outline other = o;
          for (const size_t gone : {std::max(i, next), std::min(i, next)}) other.erase(other.begin() + static_cast<std::ptrdiff_t>(gone));
          const auto now = [&](size_t was) { return was - (was > i ? 1 : 0) - (was > next ? 1 : 0); };
          const P line = c - a;
          for (int k = 0; k < 2; ++k) if (std::fabs(k ? line.y : line.x) < 1.2f && Length(line) > 2.0f) Align(other, now(before), now(after), k);
          const size_t m = other.size();
          if (Try(which, std::move(other), now(before) + m - 1, 4)) {
            any = true;
            continue;
          }
        }
        // The corner goes.
        Outline other = o;
        other.erase(other.begin() + static_cast<std::ptrdiff_t>(i));
        const size_t m = other.size();
        if (Try(which, std::move(other), i + m - 2, 4)) {
          any = true;
          if (i > 0) --i;
          continue;
        }
      }
      if (habits_.round > 0.0f && outlines[which][i].round < kSmallRound && outlines[which][i].round != habits_.round) {
        Outline other = outlines[which];
        other[i].round = habits_.round;
        any = Try(which, std::move(other), i + n - 1, 3) || any;
      }
      if (outlines[which][i].round > 0.0f) {
        Outline other = outlines[which];
        other[i].round = 0.0f;
        any = Try(which, std::move(other), i + n - 1, 3) || any;
      } else {
        Outline other = outlines[which];
        other[i].round = 0.8f;
        any = Try(which, std::move(other), i + n - 1, 3) || any;
      }
      any = Straighten(which, i) || any;
    }
    return any;
  }

  static constexpr float kInside = 0.25f;
  std::span<const float> least_, most_;
  int width_, height_;
  FontHabits habits_;
  float lean_, square_, weight_ = 1.0f;
  Raster raster_;
};

}  // namespace

CornerCurve CurveAt(const Outline& o, size_t i) {
  return Curve(o[(i + o.size() - 1) % o.size()], o[i], o[(i + 1) % o.size()]);
}

namespace {

// The outlines with one half made the other's mirror image, left and right (axis 0) or top and bottom (1), in the
// straightened letter; `far` keeps the half with the larger numbers. Empty if they can't be cut so simply.
std::vector<Outline> Mirrored(const std::vector<Outline>& outlines, int axis, bool far) {
  const auto along = [&](const OutlineCorner& c) { return axis ? c.y : c.x; };
  float low = 1.0e9f, high = -1.0e9f;
  for (const Outline& o : outlines) for (const OutlineCorner& c : o) low = std::min(low, along(c)), high = std::max(high, along(c));
  const float middle = (low + high) * 0.5f;
  const auto kept = [&](const OutlineCorner& c) { return far ? along(c) > middle : along(c) < middle; };
  const auto mirror = [&](OutlineCorner c) {
    (axis ? c.y : c.x) = middle * 2.0f - along(c);
    return c;
  };
  std::vector<Outline> out;
  for (const Outline& o : outlines) {
    const size_t n = o.size();
    std::vector<size_t> into, from;  // the lines that cross the middle, by their first corner
    for (size_t i = 0; i < n; ++i) {
      if (!kept(o[i]) && kept(o[(i + 1) % n])) into.push_back(i);
      if (kept(o[i]) && !kept(o[(i + 1) % n])) from.push_back(i);
    }
    if (into.empty()) {
      if (!kept(o[0])) continue;
      Outline other;
      for (size_t i = n; i-- > 0;) other.push_back(mirror(o[i]));
      out.push_back(o);
      out.push_back(std::move(other));
      continue;
    }
    if (into.size() != 1) return {};
    const auto cut = [&](size_t i) {
      const OutlineCorner a = o[i], b = o[(i + 1) % n];
      const float t = (middle - along(a)) / (along(b) - along(a));
      return OutlineCorner{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, 0.0f};
    };
    Outline half;
    for (size_t i = (into[0] + 1) % n;; i = (i + 1) % n) {
      half.push_back(o[i]);
      if (i == from[0]) break;
    }
    Outline whole = half;
    // A line that crosses squarely goes straight on; any other makes a corner on the middle.
    const auto square = [&](size_t i) { return axis ? o[i].x == o[(i + 1) % n].x : o[i].y == o[(i + 1) % n].y; };
    if (!square(from[0])) whole.push_back(cut(from[0]));
    for (size_t i = half.size(); i-- > 0;) whole.push_back(mirror(half[i]));
    if (!square(into[0])) whole.push_back(cut(into[0]));
    if (whole.size() < 3) return {};
    out.push_back(std::move(whole));
  }
  return out;
}

}  // namespace

std::vector<Outline> TraceLetter(std::span<const float> least, std::span<const float> most, int width, int height, const FontHabits& habits, int way) {
  if (width <= 0 || height <= 0 || std::min(least.size(), most.size()) < static_cast<size_t>(width) * height) return {};
  std::vector<float> coverage(static_cast<size_t>(width) * height);  // likely; what may be clear or solid is
  for (size_t i = 0; i < coverage.size(); ++i) coverage[i] = least[i] <= 0.0f ? 0.0f : most[i] >= 1.0f ? 1.0f : (least[i] + most[i]) * 0.5f;
  // Strokes thinner than a pixel never get to solid ink: the edge is halfway up to what this letter's do get to.
  std::vector<float> peaks;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const auto at = [&](int px, int py) { return px < 0 || py < 0 || px >= width || py >= height ? 0.0f : coverage[static_cast<size_t>(py) * width + px]; };
      const float c = at(x, y);
      if (c > 0.15f && ((c >= at(x - 1, y) && c >= at(x + 1, y)) || (c >= at(x, y - 1) && c >= at(x, y + 1)))) peaks.push_back(c);
    }
  }
  if (peaks.empty()) return {};
  std::sort(peaks.begin(), peaks.end());
  const float level = std::clamp(peaks[peaks.size() / 3] * 0.5f, 0.2f, 0.5f);

  // Lines round the ink, thinned; at another level, strokes that touch may come apart and gaps close.
  constexpr std::pair<float, float> kStarts[] = {{1.0f, 0.12f}, {1.0f, 0.2f}, {1.0f, 0.3f}, {1.0f, 0.45f}, {1.35f, 0.2f}, {0.75f, 0.2f}};
  std::vector<Outline> best;  // straightened
  float bestScore = 0.0f, wrong = 1.0e9f;
  const auto run = [&](Fitter& fitter, float allowed) {
    if (fitter.outlines.empty()) return;
    fitter.Run();
    const float score = fitter.Score() + (fitter.Crosses() ? 1.0f : 0.0f), off = fitter.Wrong();
    if (!best.empty() && (score >= bestScore || off > allowed)) return;
    bestScore = score, wrong = off;
    best = fitter.outlines;
  };
  const auto begin = [&](int which, float exact, float square) {
    Fitter fitter(least, most, width, height, habits, exact, square);
    for (const std::vector<P>& line : Contours(coverage, width, height, level * kStarts[which].first)) {
      if (std::fabs(Area(line)) < 0.1f) continue;
      Outline o = Thinned(line, kStarts[which].second);
      for (OutlineCorner& c : o) c.x = std::clamp(c.x, 0.0f, static_cast<float>(width)), c.y = std::clamp(c.y, 0.0f, static_cast<float>(height));
      if (o.size() >= 3) fitter.outlines.push_back(fitter.Straight(std::move(o)));
    }
    run(fitter, 1.0e9f);
  };
  const auto mirror = [&](const std::vector<Outline>& whole, int way, float exact, float square, float allowed) {
    Fitter fitter(least, most, width, height, habits, exact, square);
    fitter.outlines = Mirrored(whole, way / 2, way % 2 != 0);
    run(fitter, allowed);
  };
  if (way >= 0 && way < kTraceWays) {
    const float exact = way / 6 % 2 ? 3.0f : 1.0f, square = way / 12 % 2 ? 4.0f : 1.0f;
    begin(way % 6, exact, square);
    if (way >= 24) {
      const std::vector<Outline> whole = std::move(best);
      best.clear();
      mirror(whole, way / 24 - 1, exact, square, 1.0e9f);
      if (best.empty()) best = whole;
    }
  } else {  // which moves are found depends on where they start: the best of a few
    for (const int which : {0, 1, 2, 3, 5}) begin(which, 1.0f, 1.0f);
    for (const int first : {0, 2}) {
      const std::vector<Outline> whole = best;
      for (const int side : {0, 1}) mirror(whole, first + side, 1.0f, 1.0f, std::max(wrong * 1.05f, 0.6f));  // not at the price of a tail
    }
  }
  const Fitter fitter(least, most, width, height, habits);
  for (Outline& o : best) o = fitter.Leaning(std::move(o));
  return best;
}

FontHabits FindHabits(std::span<const std::vector<Outline>> letters, const FontHabits& known) {
  std::vector<std::pair<float, float>> leans;  // with the lines' lengths
  float all = 0.0f;
  for (const std::vector<Outline>& letter : letters) {
    for (const Outline& o : letter) {
      for (size_t i = 0; i < o.size(); ++i) {
        const P d = At(o[(i + 1) % o.size()]) - At(o[i]);
        if (std::fabs(d.y) < 4.0f || std::fabs(d.x) > std::fabs(d.y) * 0.5f) continue;
        leans.push_back({-d.x / d.y, Length(d)});
        all += Length(d);
      }
    }
  }
  std::sort(leans.begin(), leans.end());
  float sum = 0.0f;
  FontHabits found;
  for (const auto& [lean, length] : leans) {
    if ((sum += length) < all * 0.5f) continue;
    found.lean = std::fabs(lean) < 0.04f ? 0.0f : lean;
    break;
  }
  if (known.lean == 0.0f && found.lean != 0.0f) return found;  // the corners are only square once that is known
  std::vector<float> rounds;
  for (const std::vector<Outline>& letter : letters) {
    for (const Outline& o : letter) {
      for (size_t i = 0; i < o.size(); ++i) {
        P in = At(o[i]) - At(o[(i + o.size() - 1) % o.size()]), out = At(o[(i + 1) % o.size()]) - At(o[i]);
        in.x += found.lean * in.y, out.x += found.lean * out.y;
        const float lengths = Length(in) * Length(out);
        // Only where ink sticks out: the outside of letters runs that way round.
        if (lengths <= 0.0f || std::fabs(in.x * out.x + in.y * out.y) > lengths * 0.2f || in.x * out.y - in.y * out.x > 0.0f) continue;
        if (o[i].round < kSmallRound) rounds.push_back(o[i].round);
      }
    }
  }
  if (rounds.size() < 8) return found;
  std::nth_element(rounds.begin(), rounds.begin() + static_cast<std::ptrdiff_t>(rounds.size() / 2), rounds.end());
  found.round = rounds[rounds.size() / 2];
  return found;
}

std::vector<float> DrawOutlines(std::span<const Outline> outlines, int width, int height, int scale) {
  Raster r(width * scale, height * scale);
  for (const Outline& o : outlines) {
    for (size_t i = 0; i < o.size(); ++i) Draw(r, CurveAt(o, i), CurveAt(o, (i + 1) % o.size()), 1.0f, static_cast<float>(scale));
  }
  std::vector<float> out(static_cast<size_t>(r.width) * r.height);
  for (int y = 0; y < r.height; ++y) {
    float cover = 0.0f;
    for (int x = 0; x < r.width; ++x) {
      cover += r.area[static_cast<size_t>(y) * (r.width + 2) + x];
      out[static_cast<size_t>(y) * r.width + x] = std::clamp(cover, 0.0f, 1.0f);
    }
  }
  return out;
}

}  // namespace ssx::games::common
