// ui, wide layout: the screen covering borders laid out over the whole display (ui_wide.h).

#include "ui/ui_wide.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace detip::native::ui::runtime {

namespace {

using render::ui::UiDraw;
using render::ui::UiProgram;

// The skin visuals that cover a console's whole screen (aid_xuipackage_pinata_skins): the loading screen, the
// transition wipes of the journal, the shops, the house, the sub gardens and the front end, and the remote camera's
// frames (the romance, the new pinata's and the cutscenes'). Each is a 1280 by 720 visual at the canvas's corner.
// `cover` names the child that covers the display at its own shape; `everyChild` lays out every child as a piece (the
// frame whose pieces are the visual's own children).
struct WideVisual {
  std::u16string_view name;
  std::u16string_view cover;
  bool everyChild = false;
};
constexpr WideVisual kWideVisuals[] = {
    {u"loading_border", u"background_image"},
    {u"journal_border_with_wipe", {}},
    {u"main_border", {}},
    {u"shop_border", {}},
    {u"bins_border", {}},
    {u"ice_border", {}},
    {u"scene_remote_camera_mate_anim", {}},
    {u"scene_remote_camera_bins", {}},
    {u"scene_remote_camera", {}},
    {u"scene_remote_camera_mate", {}, true},
    {u"journal_border", {}},
    {u"loading_border_surround", {}},
};

// The pictures that fill a scene and cover the display at their own shape on a wide one, as the loading picture does:
// the picture's id and its parent's (the scene, or the skin visual it lies in).
struct WideCoverImage {
  std::u16string_view parent;
  std::u16string_view name;
};
constexpr WideCoverImage kWideCoverImages[] = {
    {u"Ingame_SplashScreen", u"image"},  // the splash screens (the arctic, the desert, Live, Vision, the competitions)
    {u"cover_picture", u"XuiImage1"},
    {u"cover_picture1", u"XuiImage1"},
};

// How near a figure's box must lie to the canvas's to count as covering it, in canvas pixels.
constexpr float kCoverTolerance = 0.5f;

// A picture across the middle at least this wide (canvas pixels, on the axis parted) is parted like a frame's band (the
// wipe's long shadow); a narrower one (a circuit trace, a pin) moves whole to its side.
constexpr float kWidePartWidth = 400.0f;

// The canvas's middle and size.
constexpr float kMiddle[2] = {render::ui::kCanvasWidth * 0.5f, render::ui::kCanvasHeight * 0.5f};
constexpr float kSize[2] = {render::ui::kCanvasWidth, render::ui::kCanvasHeight};

const WideVisual* Find(const Element* visual) {
  if (visual == nullptr) {
    return nullptr;
  }
  for (const WideVisual& wide : kWideVisuals) {
    if (visual->id == wide.name) {
      return &wide;
    }
  }
  return nullptr;
}

// A point of the element's space on the canvas through its transform (the row vector convention XUI's matrices use).
std::array<float, 2> OnCanvas(const ml::mlMtx44& m, float x, float y) {
  return {x * m.m[0][0] + y * m.m[1][0] + m.m[3][0], x * m.m[0][1] + y * m.m[1][1] + m.m[3][1]};
}

// The element's box on the canvas: left, top, right, bottom.
std::array<float, 4> BoxOnCanvas(const Element* element, const ml::mlMtx44& m) {
  const std::array<float, 2> corners[4] = {OnCanvas(m, 0.0f, 0.0f), OnCanvas(m, element->width, 0.0f), OnCanvas(m, element->width, element->height), OnCanvas(m, 0.0f, element->height)};
  std::array<float, 4> box = {corners[0][0], corners[0][1], corners[0][0], corners[0][1]};
  for (const auto& corner : corners) {
    box = {std::min(box[0], corner[0]), std::min(box[1], corner[1]), std::max(box[2], corner[0]), std::max(box[3], corner[1])};
  }
  return box;
}

bool IsA(const Element* element, BuiltInKind kind) {
  return ElementIsA(element, BuiltIn(kind));
}

}  // namespace

std::array<float, 2> WideRoom(float display_aspect) {
  constexpr float kAspect = render::ui::kCanvasAspect;
  if (display_aspect > kAspect * 1.001f) {
    return {kMiddle[0] * (display_aspect / kAspect - 1.0f), 0.0f};
  }
  if (display_aspect > 0.0f && display_aspect < kAspect / 1.001f) {
    return {0.0f, kMiddle[1] * (kAspect / display_aspect - 1.0f)};
  }
  return {0.0f, 0.0f};
}

bool IsWideVisual(const Element* visual) {
  return Find(visual) != nullptr && IsA(visual, BuiltInKind::kVisual);
}

WideChild WideChildOf(const Element* visual, const Element* child) {
  const WideVisual* wide = Find(visual);
  if (wide == nullptr || child == nullptr) {
    return WideChild::kNone;
  }
  if (!wide->cover.empty() && child->id == wide->cover) {
    return WideChild::kCover;
  }
  if (wide->everyChild || std::u16string_view(child->id).starts_with(u"border") || child->id == u"maskingBackground") {
    return WideChild::kPieces;
  }
  return WideChild::kNone;
}

WideFrame WideFrameOf(const Element* group, const ml::mlMtx44& transform, const std::array<float, 2>& room) {
  // At rest a group stands at its position on the visual, which stands at the canvas's corner, at scale 1: the canvas's
  // middle is this point of the group's space. Its animation (a zoom about its pivot, a drop) carries that point along.
  WideFrame frame;
  frame.part = OnCanvas(transform, kMiddle[0] - group->position.x, kMiddle[1] - group->position.y);
  const float scale[2] = {std::hypot(transform.m[0][0], transform.m[0][1]), std::hypot(transform.m[1][0], transform.m[1][1])};
  frame.reach = {room[0] * scale[0], room[1] * scale[1]};
  return frame;
}

WideMode WideModeOf(const Element* element, const ml::mlMtx44& transform) {
  if (IsA(element, BuiltInKind::kFigure) || IsA(element, BuiltInKind::kNineGrid)) {
    return WideMode::kPart;
  }
  if (IsA(element, BuiltInKind::kImage) || IsA(element, BuiltInKind::kImagePresenter)) {
    const std::array<float, 4> box = BoxOnCanvas(element, transform);
    if (box[2] - box[0] >= kWidePartWidth && box[0] < kMiddle[0] && box[2] > kMiddle[0]) {
      return WideMode::kPart;
    }
  }
  return WideMode::kShift;
}

WideMode WideSceneModeOf(const Element* element, const ml::mlMtx44& transform) {
  if (IsA(element, BuiltInKind::kFigure)) {
    const std::array<float, 4> box = BoxOnCanvas(element, transform);
    const bool covers = std::abs(box[0]) <= kCoverTolerance && std::abs(box[1]) <= kCoverTolerance && std::abs(box[2] - kSize[0]) <= kCoverTolerance && std::abs(box[3] - kSize[1]) <= kCoverTolerance;
    return covers ? WideMode::kBackdrop : WideMode::kNone;
  }
  if (element->parent != nullptr && IsA(element, BuiltInKind::kImage)) {
    for (const WideCoverImage& cover : kWideCoverImages) {
      if (element->id == cover.name && element->parent->id == cover.parent) {
        return WideMode::kCover;
      }
    }
  }
  return WideMode::kNone;
}

std::array<float, 2> WideGrowPoint(std::array<float, 2> point, const Element* element, const ml::mlMtx44& transform, const std::array<float, 2>& room) {
  // The room in the figure's own units: the canvas room over the figure's scale on each axis.
  const float scale[2] = {std::hypot(transform.m[0][0], transform.m[0][1]), std::hypot(transform.m[1][0], transform.m[1][1])};
  const float middle[2] = {element->width * 0.5f, element->height * 0.5f};
  for (int axis = 0; axis < 2; ++axis) {
    const float grow = scale[axis] > 1e-6f ? room[axis] / scale[axis] : 0.0f;
    point[axis] += point[axis] < middle[axis] ? -grow : grow;
  }
  return point;
}

bool WideAdjust(UiDraw* draw, WideMode mode, const WideFrame& frame, const std::array<float, 2>& room) {
  if (mode == WideMode::kNone || mode == WideMode::kBackdrop || draw->vertices.empty()) {
    return true;
  }
  if (draw->program != UiProgram::kSolid && draw->program != UiProgram::kTexture && draw->program != UiProgram::kRadial && draw->program != UiProgram::kImage) {
    return false;
  }
  // The draw's WorldViewProj (MakeDraw): a vertex (px, py) lands at (a px + b py + tx, c px + d py + ty) on the canvas.
  // A draw turned out of the screen's plane (w depending on the point) is left as it is.
  const auto& vs = draw->constants.vs;
  const float a = vs[0][0], b = vs[0][1], c = vs[1][0], d = vs[1][1];
  const float determinant = a * d - b * c;
  if (std::abs(vs[3][0]) + std::abs(vs[3][1]) > 1e-6f || std::abs(determinant) < 1e-12f) {
    return false;
  }
  const auto canvas = [&](const render::ui::UiVertex& v) {
    return std::array<float, 2>{a * v.position[0] + b * v.position[1] + vs[0][3], c * v.position[0] + d * v.position[1] + vs[1][3]};
  };
  // A move on the canvas as a move of the vertex in the draw's own space.
  const auto move = [&](render::ui::UiVertex& v, float dx, float dy) {
    v.position[0] += (d * dx - b * dy) / determinant;
    v.position[1] += (a * dy - c * dx) / determinant;
  };
  const auto side = [&](float at, int axis) { return at < frame.part[axis] ? -1.0f : 1.0f; };

  if (mode == WideMode::kCover) {
    const float scale = std::max((kSize[0] + 2.0f * room[0]) / kSize[0], (kSize[1] + 2.0f * room[1]) / kSize[1]);
    for (render::ui::UiVertex& v : draw->vertices) {
      const std::array<float, 2> p = canvas(v);
      move(v, (scale - 1.0f) * (p[0] - frame.part[0]), (scale - 1.0f) * (p[1] - frame.part[1]));
    }
    return true;
  }
  if (mode == WideMode::kShift) {
    std::array<float, 2> centre = {0.0f, 0.0f};
    for (const render::ui::UiVertex& v : draw->vertices) {
      const std::array<float, 2> p = canvas(v);
      centre = {centre[0] + p[0], centre[1] + p[1]};
    }
    const float count = static_cast<float>(draw->vertices.size());
    const float dx = side(centre[0] / count, 0) * frame.reach[0];
    const float dy = side(centre[1] / count, 1) * frame.reach[1];
    for (render::ui::UiVertex& v : draw->vertices) {
      move(v, dx, dy);
    }
    return true;
  }
  for (render::ui::UiVertex& v : draw->vertices) {  // kPart
    const std::array<float, 2> p = canvas(v);
    move(v, side(p[0], 0) * frame.reach[0], side(p[1], 1) * frame.reach[1]);
  }
  return true;
}

std::vector<WideRowCopy> WideRowCopies(const std::vector<const Element*>& members, const std::vector<ml::mlMtx44>& transforms, const WideFrame& frame) {
  std::vector<WideRowCopy> copies;
  for (int axis = 0; axis < 2; ++axis) {
    const float reach = frame.reach[axis];
    if (reach <= 0.0f) {
      continue;
    }
    // The pictures that may make a row: the same texture at the same size and turn, in a line across this axis.
    struct Member {
      const Element* element;
      float along;
    };
    using Key = std::tuple<std::u16string, long, long, long, long, long>;
    std::map<Key, std::vector<Member>> rows;
    for (size_t i = 0; i < members.size(); ++i) {
      const Element* member = members[i];
      if (!member->shown || member->opacity <= 0.0f || member->imagePath.empty() || !IsA(member, BuiltInKind::kImage)) {
        continue;
      }
      const ml::mlMtx44& m = transforms[i];
      const std::array<float, 2> centre = OnCanvas(m, member->width * 0.5f, member->height * 0.5f);
      const Key key{member->imagePath, std::lround(member->width), std::lround(member->height), std::lround(m.m[0][0] * 100.0f), std::lround(m.m[0][1] * 100.0f), std::lround(centre[1 - axis] / 4.0f)};
      rows[key].push_back({member, centre[axis]});
    }
    for (auto& [key, row] : rows) {
      constexpr size_t kRowMembers = 5;
      if (row.size() < kRowMembers) {
        continue;
      }
      std::sort(row.begin(), row.end(), [](const Member& x, const Member& y) { return x.along < y.along; });
      std::vector<float> steps;
      for (size_t i = 1; i < row.size(); ++i) {
        steps.push_back(row[i].along - row[i - 1].along);
      }
      std::vector<float> sorted = steps;
      std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
      const float step = sorted[sorted.size() / 2];
      if (step <= 1.0f || std::any_of(steps.begin(), steps.end(), [step](float s) { return std::abs(s - step) > step * 0.25f; })) {
        continue;  // not evenly spaced: not a row
      }
      // The members either side of the part: the last before it moves back by the reach, the first after it forward.
      auto after = std::find_if(row.begin(), row.end(), [&](const Member& m) { return m.along >= frame.part[axis]; });
      if (after == row.begin() || after == row.end()) {
        continue;
      }
      const Member& before = *(after - 1);
      const float gap = (after->along + reach) - (before.along - reach);
      const long count = std::lround(gap / step) - 1;
      for (long k = 1; k <= count; ++k) {
        WideRowCopy copy;
        copy.member = before.element;
        copy.offset[axis] = (before.along - reach) + gap * static_cast<float>(k) / static_cast<float>(count + 1) - before.along;
        copies.push_back(copy);
      }
    }
  }
  return copies;
}

}  // namespace detip::native::ui::runtime
