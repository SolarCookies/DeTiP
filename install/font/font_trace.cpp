#include "install/font/font_trace.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace detip::install::font {

namespace {

constexpr int32_t kUpsample = 4;          // samples a pixel on each axis
constexpr int32_t kBorder = 2;            // empty pixels around the glyph, so every loop closes
constexpr float kIso = 0.5f;              // the coverage the edge is drawn at
constexpr float kSpeckArea = 0.08f;       // loops enclosing less (square pixels) are noise
constexpr float kTolerance = 0.06f;       // the simplified loop stays this close to the traced one (pixels)
constexpr float kCornerCut = 0.1f;        // a vertex the spline would miss by more stays on curve (pixels)
constexpr float kCornerTurn = 1.15f;      // and so does one that turns more than this (radians, about 66 degrees)
constexpr int32_t kSmoothPasses = 3;      // Taubin smoothing of the traced loop: the 4 bit coverage's steps, evened
constexpr float kSmoothIn = 0.5f;         // without the loop shrinking (each pass pulls in, then pushes out a little more)
constexpr float kSmoothOut = -0.53f;

struct Point {
  float x = 0.0f;
  float y = 0.0f;
};

Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(Point a, float s) { return {a.x * s, a.y * s}; }
float Cross(Point a, Point b) { return a.x * b.y - a.y * b.x; }
float Dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
float Length(Point a) { return std::sqrt(Dot(a, a)); }

// The Catmull-Rom weights of the four samples around a point `t` of the way from the second to the third.
std::array<float, 4> CubicWeights(float t) {
  const float t2 = t * t, t3 = t2 * t;
  return {0.5f * (-t3 + 2.0f * t2 - t), 0.5f * (3.0f * t3 - 5.0f * t2 + 2.0f), 0.5f * (-3.0f * t3 + 4.0f * t2 + t), 0.5f * (t3 - t2)};
}

// The samples along an axis that ink from pixel `first` to `last` reaches, one empty sample more at either end, of the `count` a
// whole cell has.
struct Reach {
  int32_t first = 0;
  int32_t count = 0;
};

Reach ReachOf(int32_t first, int32_t last, int32_t count) {
  // A sample takes the two pixel centres on either side of it.
  const int32_t from = std::max((first + kBorder - 2) * kUpsample, 0);
  const int32_t to = std::min((last + kBorder + 3) * kUpsample, count - 1);
  return {from, to - from + 1};
}

// The coverage upsampled: a grid of (width + 2 * kBorder) * kUpsample + 1 columns and as many rows; sample (i, j) is at
// pixel coordinate (i / kUpsample - kBorder, j / kUpsample - kBorder), the pixels' samples at their centres. Only the part the
// ink reaches is held, its samples counted from its own corner; a glyph fills a small part of its cell.
class Field {
 public:
  Field(const uint8_t* coverage, uint32_t width, uint32_t height, uint32_t maximum) {
    int32_t left = int32_t(width), right = -1, top = int32_t(height), bottom = -1;
    for (int32_t r = 0; r < int32_t(height); ++r) {
      for (int32_t c = 0; c < int32_t(width); ++c) {
        if (coverage[size_t(r) * width + size_t(c)] == 0) continue;
        left = std::min(left, c);
        right = std::max(right, c);
        top = std::min(top, r);
        bottom = r;
      }
    }
    if (right < 0) return;
    const Reach over = ReachOf(left, right, (int32_t(width) + 2 * kBorder) * kUpsample + 1);
    const Reach along = ReachOf(top, bottom, (int32_t(height) + 2 * kBorder) * kUpsample + 1);
    first_column_ = over.first;
    first_row_ = along.first;
    columns_ = over.count;
    rows_ = along.count;
    const auto pixel = [&](int32_t c, int32_t r) -> float {
      if (c < 0 || r < 0 || c >= int32_t(width) || r >= int32_t(height)) return 0.0f;
      return float(coverage[size_t(r) * width + size_t(c)]) / float(maximum);
    };
    // The taps and weights of each sample position along an axis: the pixel centres at c + 0.5.
    struct Taps {
      int32_t first = 0;
      std::array<float, 4> weights{};
    };
    const auto taps = [](int32_t first, int32_t count) {
      std::vector<Taps> out(static_cast<size_t>(count));
      for (int32_t i = 0; i < count; ++i) {
        const float at = float(first + i) / float(kUpsample) - float(kBorder) - 0.5f;
        const float base = std::floor(at);
        out[size_t(i)] = {int32_t(base) - 1, CubicWeights(at - base)};
      }
      return out;
    };
    const std::vector<Taps> across = taps(first_column_, columns_);
    const std::vector<Taps> down = taps(first_row_, rows_);
    // Across each pixel row first, then down.
    std::vector<float> rowPass(size_t(height) * size_t(columns_));
    for (int32_t r = top; r <= bottom; ++r) {
      for (int32_t i = 0; i < columns_; ++i) {
        const Taps& t = across[size_t(i)];
        float sum = 0.0f;
        for (int32_t k = 0; k < 4; ++k) sum += t.weights[size_t(k)] * pixel(t.first + k, r);
        rowPass[size_t(r) * size_t(columns_) + size_t(i)] = sum;
      }
    }
    values_.assign(size_t(columns_) * size_t(rows_), 0.0f);
    for (int32_t j = 0; j < rows_; ++j) {
      const Taps& t = down[size_t(j)];
      for (int32_t k = 0; k < 4; ++k) {
        const int32_t r = t.first + k;
        if (r < top || r > bottom) continue;
        const float w = t.weights[size_t(k)];
        const float* source = rowPass.data() + size_t(r) * size_t(columns_);
        float* target = values_.data() + size_t(j) * size_t(columns_);
        for (int32_t i = 0; i < columns_; ++i) target[i] += w * source[i];
      }
    }
  }

  int32_t columns() const { return columns_; }
  int32_t rows() const { return rows_; }
  float At(int32_t i, int32_t j) const { return values_[size_t(j) * size_t(columns_) + size_t(i)]; }
  bool Inside(int32_t i, int32_t j) const { return At(i, j) >= kIso; }
  // The position in pixels of the point `t` of the way from sample (i, j) to (i2, j2).
  Point Position(int32_t i, int32_t j, int32_t i2, int32_t j2, float t) const {
    const float x = float(first_column_ + i) + t * float(i2 - i), y = float(first_row_ + j) + t * float(j2 - j);
    return {x / float(kUpsample) - float(kBorder), y / float(kUpsample) - float(kBorder)};
  }

 private:
  int32_t first_column_ = 0;
  int32_t first_row_ = 0;
  int32_t columns_ = 0;
  int32_t rows_ = 0;
  std::vector<float> values_;
};

// Marching squares over the field: the closed loops where it crosses kIso, in pixels (y down).
std::vector<std::vector<Point>> TraceLoops(const Field& field) {
  const int32_t columns = field.columns(), rows = field.rows();
  // A crossing is on a grid edge: 2 * (j * columns + i) the edge from sample (i, j) to (i + 1, j), plus 1 the edge to
  // (i, j + 1). Each crossing joins two segments, in the two cells beside its edge.
  const auto across = [&](int32_t i, int32_t j) { return 2 * (j * columns + i); };
  const auto downward = [&](int32_t i, int32_t j) { return 2 * (j * columns + i) + 1; };
  std::vector<std::array<int32_t, 2>> links(size_t(2 * columns * rows), {-1, -1});
  const auto link = [&](int32_t a, int32_t b) {
    for (const auto [from, to] : {std::pair{a, b}, std::pair{b, a}}) {
      std::array<int32_t, 2>& slot = links[size_t(from)];
      (slot[0] < 0 ? slot[0] : slot[1]) = to;
    }
  };
  for (int32_t j = 0; j + 1 < rows; ++j) {
    for (int32_t i = 0; i + 1 < columns; ++i) {
      // The corners clockwise from the top left and the edges after each: top, right, bottom, left.
      const bool in[4] = {field.Inside(i, j), field.Inside(i + 1, j), field.Inside(i + 1, j + 1), field.Inside(i, j + 1)};
      const int32_t edge[4] = {across(i, j), downward(i + 1, j), across(i, j + 1), downward(i, j)};
      int32_t crossed[4];
      int32_t count = 0;
      for (int32_t e = 0; e < 4; ++e) {
        if (in[e] != in[(e + 1) % 4]) crossed[count++] = e;
      }
      if (count == 2) {
        link(edge[crossed[0]], edge[crossed[1]]);
      } else if (count == 4) {
        // A saddle: the cell's mean says whether its inside corners join. Corner k sits between edges k - 1 and k; the
        // corners cut off are the outside ones when the middle is inside, else the inside ones.
        const float mean = 0.25f * (field.At(i, j) + field.At(i + 1, j) + field.At(i + 1, j + 1) + field.At(i, j + 1));
        const bool middleIn = mean >= kIso;
        for (int32_t k = 0; k < 4; ++k) {
          if (in[k] != middleIn) link(edge[(k + 3) % 4], edge[k]);
        }
      }
    }
  }
  // Where each crossing is: along its edge, at the linear crossing of kIso.
  const auto position = [&](int32_t id) {
    const int32_t cell = id / 2;
    const int32_t i = cell % columns, j = cell / columns;
    const int32_t i2 = (id & 1) != 0 ? i : i + 1;
    const int32_t j2 = (id & 1) != 0 ? j + 1 : j;
    const float a = field.At(i, j), b = field.At(i2, j2);
    const float t = std::clamp((kIso - a) / (b - a), 0.0f, 1.0f);
    return field.Position(i, j, i2, j2, t);
  };
  std::vector<std::vector<Point>> loops;
  std::vector<bool> visited(links.size(), false);
  for (int32_t start = 0; start < int32_t(links.size()); ++start) {
    if (visited[size_t(start)] || links[size_t(start)][0] < 0) continue;
    std::vector<Point> loop;
    int32_t previous = -1, at = start;
    while (!visited[size_t(at)]) {
      visited[size_t(at)] = true;
      loop.push_back(position(at));
      const std::array<int32_t, 2>& next = links[size_t(at)];
      const int32_t to = next[0] != previous ? next[0] : next[1];
      previous = at;
      at = to;
      if (at < 0) break;
    }
    if (loop.size() >= 3) loops.push_back(std::move(loop));
  }
  return loops;
}

float SignedArea(const std::vector<Point>& loop) {
  float area = 0.0f;
  for (size_t k = 0; k < loop.size(); ++k) area += Cross(loop[k], loop[(k + 1) % loop.size()]);
  return 0.5f * area;
}

// The loop smoothed in place: each point moved toward its neighbours' middle, then away from it (Taubin's lambda and
// mu), which evens out the steps of the 4 bit coverage and keeps the loop's size.
void Smooth(std::vector<Point>& loop) {
  const size_t n = loop.size();
  std::vector<Point> moved(n);
  for (int32_t pass = 0; pass < kSmoothPasses; ++pass) {
    for (const float weight : {kSmoothIn, kSmoothOut}) {
      for (size_t k = 0; k < n; ++k) {
        const Point middle = (loop[(k + n - 1) % n] + loop[(k + 1) % n]) * 0.5f;
        moved[k] = loop[k] + (middle - loop[k]) * weight;
      }
      loop.swap(moved);
    }
  }
}

// The distance from p to the segment from a to b.
float SegmentDistance(Point p, Point a, Point b) {
  const Point ab = b - a;
  const float length2 = Dot(ab, ab);
  const float t = length2 > 0.0f ? std::clamp(Dot(p - a, ab) / length2, 0.0f, 1.0f) : 0.0f;
  return Length(p - (a + ab * t));
}

// Douglas-Peucker on the open run loop[first..last] (indices taken round the loop): the kept indices after first, up
// to and with last.
void Simplify(const std::vector<Point>& loop, size_t first, size_t last, std::vector<size_t>& kept) {
  const size_t n = loop.size();
  const size_t span = (last + n - first) % n;
  float worst = 0.0f;
  size_t worstAt = first;
  for (size_t step = 1; step < span; ++step) {
    const size_t k = (first + step) % n;
    const float d = SegmentDistance(loop[k], loop[first], loop[last]);
    if (d > worst) {
      worst = d;
      worstAt = k;
    }
  }
  if (worst > kTolerance) {
    Simplify(loop, first, worstAt, kept);
    Simplify(loop, worstAt, last, kept);
  } else {
    kept.push_back(last);
  }
}

std::vector<Point> SimplifyLoop(const std::vector<Point>& loop) {
  // Anchored at the first point and the one farthest from it.
  size_t far = 0;
  float farthest = -1.0f;
  for (size_t k = 0; k < loop.size(); ++k) {
    const float d = Length(loop[k] - loop[0]);
    if (d > farthest) {
      farthest = d;
      far = k;
    }
  }
  std::vector<size_t> kept;
  Simplify(loop, 0, far, kept);
  Simplify(loop, far, 0, kept);
  std::vector<Point> out;
  out.reserve(kept.size());
  for (const size_t k : kept) out.push_back(loop[k]);
  return out;
}

// Whether p is inside the loop (even odd).
bool Contains(const std::vector<Point>& loop, Point p) {
  bool inside = false;
  for (size_t k = 0, last = loop.size() - 1; k < loop.size(); last = k++) {
    const Point a = loop[k], b = loop[last];
    if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
  }
  return inside;
}

// The vertices of a simplified loop as a TrueType contour: off curve but at corners.
Contour ToContour(const std::vector<Point>& vertices, const GridPlacement& placement) {
  const size_t n = vertices.size();
  Contour contour;
  contour.reserve(n);
  const float units = float(placement.unitsPerPixel);
  for (size_t k = 0; k < n; ++k) {
    const Point before = vertices[(k + n - 1) % n], at = vertices[k], after = vertices[(k + 1) % n];
    // The spline passes the vertex halfway between it and the middle of its neighbours' midpoints.
    const Point middle = ((before + at) * 0.5f + (at + after) * 0.5f) * 0.5f;
    const float cut = 0.5f * Length(at - middle);
    const Point in = at - before, out = after - at;
    const float turn = std::fabs(std::atan2(Cross(in, out), Dot(in, out)));
    OutlinePoint point;
    point.x = int16_t(std::lround((placement.left + at.x) * units));
    point.y = int16_t(std::lround((placement.top - at.y) * units));
    point.onCurve = cut > kCornerCut || turn > kCornerTurn;
    // Two points at the same place after rounding add nothing.
    if (!contour.empty() && contour.back().x == point.x && contour.back().y == point.y) {
      contour.back().onCurve = contour.back().onCurve || point.onCurve;
      continue;
    }
    contour.push_back(point);
  }
  while (contour.size() > 1 && contour.front().x == contour.back().x && contour.front().y == contour.back().y) contour.pop_back();
  return contour;
}

}  // namespace

Outline TraceGlyph(const uint8_t* coverage, uint32_t width, uint32_t height, uint32_t maximum, const GridPlacement& placement) {
  Outline outline;
  if (width == 0 || height == 0 || maximum == 0) return outline;
  const Field field(coverage, width, height, maximum);
  std::vector<std::vector<Point>> loops;
  for (std::vector<Point>& loop : TraceLoops(field)) {
    if (std::fabs(SignedArea(loop)) < kSpeckArea) continue;
    Smooth(loop);
    std::vector<Point> simple = SimplifyLoop(loop);
    if (simple.size() >= 3) loops.push_back(std::move(simple));
  }
  for (size_t k = 0; k < loops.size(); ++k) {
    // TrueType's outer contours run clockwise in its y up space, a negative area there. The font's y is the pixels' y
    // turned over, which turns the area's sign too: an outer loop wants a positive area here, a hole a negative one.
    size_t depth = 0;
    for (size_t other = 0; other < loops.size(); ++other) {
      if (other != k && Contains(loops[other], loops[k][0])) ++depth;
    }
    const bool outer = depth % 2 == 0;
    const bool positive = SignedArea(loops[k]) > 0.0f;
    if (outer != positive) std::reverse(loops[k].begin(), loops[k].end());
    Contour contour = ToContour(loops[k], placement);
    if (contour.size() >= 3) outline.contours.push_back(std::move(contour));
  }
  return outline;
}

}  // namespace detip::install::font
