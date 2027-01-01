// ui, drawing: the device context's frame (XuiRenderBeginDraw to XuiRenderEndDraw), the render walk's state
// (xuiElementPushRenderState, docs/re/ui.md 3.3) and what each of XUI's drawing classes draws of itself: figures (6.1,
// 6.2 and the solid brush of 6.4), images (6.5), nine grids (6.5) and texts (ui_text.cpp). The draws are the renderer's
// UI records (render/ui/ui_draw.h), each one of the game's UI shader pairs with the constants XUI's device context set
// for it, so the pass draws them as the console did. At the end of the frame's UI the draws are handed to the renderer's
// kUi pass as one UiWork (render::renderDeviceAddToFrame); a scene drawn into its own texture hands them to the render
// device's offscreen pass instead (render::renderCommandBufferAdd), mapped from its rectangle onto the texture.
//
// An element that clips its children (ClipChildren) gives the draws under it its rect's four user clip planes, as the
// console's render walk did. Not drawn yet: gradient fills (they need a ramp texture the game makes,
// docs/native_renderer.md 9 Next 2), the colour write mask, XUI's own effects and the 4:3 view of XuiSystem_c::Draw. A
// video element draws its player's latest picture (uiXuiVideoDrawFrames has the player render it first,
// game/render/render_movie.h) over its box.

#include "ui/ui_drawing.h"
#include "ui/ui_html.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "game/db/db.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/render/render_movie.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "ml/ml_constants.h"
#include "platform/platform_input_script.h"
#include "platform/platform_log.h"
#include "render/renderer.h"
#include "render/textures/render_textures.h"

namespace detip::native::ui::runtime {

namespace {

using render::ui::UiDraw;
using render::ui::UiProgram;
using render::ui::UiVertex;
using Value = uiXuiPackageValue_s;
using ValueType = uiXuiPackageValueType;

constexpr float kPerspective = 0.001f;   // Pz[2][3] of xuiDCComputeWorldViewProj_826E27B8 (docs/re/ui.md 4.4)
constexpr float kHalfPixel = 0.5f;       // what XUI's textured callers subtract from their positions (slot 57)
constexpr uint32_t kDefaultFill = 0xFF0F0F80u;    // FillColor's default
constexpr uint32_t kDefaultStroke = 0xFF0F0FEBu;  // StrokeColor's default
constexpr uint32_t kCurveSteps = 12;     // the steps a bezier segment is flattened into
constexpr uint32_t kStandardDefinitionLines = 576;  // XuiVideo took the BT.709 shader for pictures taller than this

// FillType (the fill brush's kind).
constexpr uint32_t kFillNone = 0;
constexpr uint32_t kFillSolid = 1;
constexpr uint32_t kFillTexture = 4;

// XuiImage's SizeMode bits, as Xui___ComputeBrushXFormForObject_826D0540 tests them in this order (ImageRect).
constexpr uint32_t kSizeAuto = 1;               // the element takes the texture's size
constexpr uint32_t kSizeCentre = 2;             // the texture at its own size in the middle
constexpr uint32_t kSizeStretch = 4;            // the texture over the whole element
constexpr uint32_t kSizeKeepAspect = 8;         // fitted inside keeping its shape, from the top left corner
constexpr uint32_t kSizeKeepAspectCentre = 16;  // fitted inside keeping its shape, in the middle

// The frame's XUI draws, between the device context's begin and end. The UI runs on the game's thread.
struct Drawing {
  uiXuiRenderDc_s* dc = nullptr;
  std::vector<UiDraw> draws;
  size_t lastDraws = 0;          // how many the last walk onto the canvas made, the room the next one starts with
  std::vector<DrawState> stack;  // the state of each element being rendered, the innermost last
  uint32_t scenes = 0;
  DrawTarget target;       // the canvas rectangle the draws land on their target
  bool offscreen = false;  // a scene drawn into its texture: the draws go to the device's offscreen pass
  std::array<float, 2> room = {0.0f, 0.0f};  // the room beside the canvas on the display (ui_wide.h), none offscreen
};

Drawing& TheDrawing() {
  static Drawing drawing;
  return drawing;
}

// Logged once per name: what the UI could not draw.
bool FirstTime(const std::string& what) {
  static std::unordered_set<std::string> logged;
  return logged.insert(what).second;
}

// XUI's blend modes as the renderer's blend state (xuiDCApplyBlendMode_826E39D8, docs/re/ui.md 6.8); separate alpha
// is off, so alpha takes the same factors. A mode XUI does not know keeps the normal blend.
render::BlendState BlendOf(uint32_t mode) {
  using render::Blend;
  using render::BlendOp;
  switch (mode) {
    case 2: return {true, Blend::kZero, Blend::kSrcColor, BlendOp::kAdd};       // multiply
    case 3: return {true, Blend::kOne, Blend::kOne, BlendOp::kMin};             // darken
    case 4: return {true, Blend::kOne, Blend::kOne, BlendOp::kMax};             // lighten
    case 5: return {true, Blend::kSrcAlpha, Blend::kOne, BlendOp::kAdd};        // additive
    case 6: return {true, Blend::kSrcAlpha, Blend::kOne, BlendOp::kSubtract};   // subtract
    default: return render::kAlphaBlend;                                         // 1, normal
  }
}

// The first value of a property in a list of package properties, null when the list has none.
const Value* Find(const std::vector<uiXuiPackageProp_s>& props, std::u16string_view name) {
  for (const uiXuiPackageProp_s& prop : props) {
    if (prop.name == name && !prop.values.empty()) {
      return &prop.values.front();
    }
  }
  return nullptr;
}

// Lets a map keyed by strings be searched with a view, without making a string to ask.
struct TextHash {
  using is_transparent = void;
  size_t operator()(std::u16string_view text) const { return std::hash<std::u16string_view>{}(text); }
};

// The texture an image path names: a texture the game made or opened ("dbtexture://<address>#", what
// uiXuiSystemControlSetTexture_Obj gives a control: a star menu leaf's icon, a button's picture) through the game's
// texture loader, asked each time as the address may later hold another texture; else the installed texture of the
// path ("file://<asset name>"), found once per path.
render::TextureId TextureOf(std::u16string_view path) {
  constexpr std::u16string_view kGameTexture = u"dbtexture://";
  if (path.substr(0, kGameTexture.size()) == kGameTexture) {
    auto* texture = static_cast<db::dbTexture_s*>(LoadTexture(path));
    return texture != nullptr ? db::dbTextureGetCurrentFrameHeader(texture).texture : render::TextureId{};
  }
  static std::unordered_map<std::u16string, render::TextureId, TextHash, std::equal_to<>> found;
  const auto known = found.find(path);
  if (known != found.end()) {
    return known->second;
  }
  constexpr std::u16string_view kFile = u"file://";
  const std::u16string_view name = path.substr(0, kFile.size()) == kFile ? path.substr(kFile.size()) : path;
  const render::TextureId texture = render::renderFindInstalledTexture(0, ToNarrow(name));
  if (!texture && FirstTime(ToNarrow(path))) {
    platform::LogWarn("ui: no installed texture for the image {}", ToNarrow(path));
  }
  found.emplace(std::u16string(path), texture);
  return texture;
}

void AddTextured(const DrawState& state, render::TextureId texture, std::vector<UiVertex>&& triangles, render::Sampling sampling = render::kLinearClamp);

// A texture's size in texels, an installed texture's or a render texture's (one the game draws into: a brush's, a
// pinata label's); false when it has none.
bool TextureSize(render::TextureId texture, float* width, float* height) {
  if (render::IsRenderTexture(texture)) {
    render::RenderTextureDesc desc;
    if (!render::renderDeviceDescribeRenderTexture(texture, &desc) || desc.width == 0 || desc.height == 0) {
      return false;
    }
    *width = static_cast<float>(desc.width);
    *height = static_cast<float>(desc.height);
    return true;
  }
  const render::Renderer* renderer = render::renderDeviceRenderer();
  const render::TextureInfo* info = renderer != nullptr && texture ? renderer->textures().Info(texture) : nullptr;
  if (info == nullptr || info->width == 0 || info->height == 0) {
    return false;
  }
  *width = static_cast<float>(info->width);
  *height = static_cast<float>(info->height);
  return true;
}

// One side of a texture as the graphics card holds it: how much of it the picture itself fills, and the last coordinate
// that samples nothing but the picture.
struct Side {
  float share = 1.0f;
  float last = 1.0f;

  float At(float coordinate) const { return std::min(coordinate * share, last); }
};

struct PictureSides {
  Side across, down;
};

// How much of a texture its picture fills. A block compressed texture is uploaded with its sides rounded up to whole
// blocks of 4 texels, while the console sampled one by its own size: a picture of 300 by 253 fills 253 of the 256 rows
// held, and drawn whole it came out squeezed with the spare rows under it. The spare texels hold whatever the block's
// encoder put there, often the opposite edge, so the picture ends at the middle of its last texel, past which linear
// sampling would mix them in.
PictureSides PictureSidesOf(render::TextureId texture) {
  const render::Renderer* renderer = render::renderDeviceRenderer();
  const render::TextureInfo* info = renderer != nullptr && texture && !render::IsRenderTexture(texture) ? renderer->textures().Info(texture) : nullptr;
  if (info == nullptr) {
    return {};
  }
  const uint32_t edge = std::max<uint32_t>(render::rhi::InfoOf(info->format).block_edge, 1);
  const auto side = [&](uint32_t texels) {
    const uint32_t held = (texels + edge - 1) / edge * edge;
    return texels == held ? Side{} : Side{static_cast<float>(texels) / static_cast<float>(held), (static_cast<float>(texels) - 0.5f) / static_cast<float>(held)};
  };
  return {side(info->width), side(info->height)};
}

UiVertex Corner(float x, float y, float u, float v) {
  UiVertex vertex{};
  vertex.position[0] = x;
  vertex.position[1] = y;
  vertex.uv[0] = u;
  vertex.uv[1] = v;
  return vertex;
}

// A rectangle as two triangles, (x0, y0) (x1, y0) (x1, y1) (x0, y0) (x1, y1) (x0, y1), as xuiDCFillRect_826E2C20 orders
// them, with its texture coordinates.
void AddQuad(std::vector<UiVertex>& out, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1) {
  const UiVertex first = Corner(x0, y0, u0, v0);
  const UiVertex across = Corner(x1, y1, u1, v1);
  out.insert(out.end(), {first, Corner(x1, y0, u1, v0), across, first, across, Corner(x0, y1, u0, v1)});
}

// ---------------------------------------------------------------------------------------------------------------------
// Figures
// ---------------------------------------------------------------------------------------------------------------------

struct Point {
  float x;
  float y;
};

// A figure's outline in the element's space: its closed cubic beziers (each point, the control point after it and the
// control point before the next) flattened, scaled from the path's box to the element's size. A figure without a path
// is the element's rectangle.
std::vector<Point> Outline(const Element* element) {
  std::vector<Point> out;
  const Value* points = Find(element->objects, u"Points");
  if (points == nullptr || points->type != ValueType::Figure || points->figure.points.empty()) {
    out = {{0.0f, 0.0f}, {element->width, 0.0f}, {element->width, element->height}, {0.0f, element->height}};
    return out;
  }
  const uiXuiPackageFigure_s& figure = points->figure;
  const float sx = figure.width != 0.0f ? element->width / figure.width : 1.0f;
  const float sy = figure.height != 0.0f ? element->height / figure.height : 1.0f;
  const size_t count = figure.points.size();
  for (size_t i = 0; i < count; ++i) {
    const std::array<float, 6>& p = figure.points[i];
    const std::array<float, 6>& next = figure.points[(i + 1) % count];
    const bool straight = p[2] == p[0] && p[3] == p[1] && p[4] == next[0] && p[5] == next[1];
    const uint32_t steps = straight ? 1 : kCurveSteps;
    for (uint32_t s = 0; s < steps; ++s) {
      const float t = static_cast<float>(s) / static_cast<float>(steps);
      const float u = 1.0f - t;
      const float x = u * u * u * p[0] + 3.0f * u * u * t * p[2] + 3.0f * u * t * t * p[4] + t * t * t * next[0];
      const float y = u * u * u * p[1] + 3.0f * u * u * t * p[3] + 3.0f * u * t * t * p[5] + t * t * t * next[1];
      const Point point{x * sx, y * sy};
      if (out.empty() || std::abs(out.back().x - point.x) > 1e-4f || std::abs(out.back().y - point.y) > 1e-4f) {
        out.push_back(point);
      }
    }
  }
  while (out.size() > 1 && std::abs(out.front().x - out.back().x) <= 1e-4f && std::abs(out.front().y - out.back().y) <= 1e-4f) {
    out.pop_back();
  }
  return out;
}

float Cross(const Point& o, const Point& a, const Point& b) {
  return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

bool Inside(const Point& p, const Point& a, const Point& b, const Point& c) {
  const float d1 = Cross(p, a, b), d2 = Cross(p, b, c), d3 = Cross(p, c, a);
  const bool negative = d1 < 0.0f || d2 < 0.0f || d3 < 0.0f;
  const bool positive = d1 > 0.0f || d2 > 0.0f || d3 > 0.0f;
  return !(negative && positive);
}

// A simple polygon as triangles, by ear clipping (XUI's shapes are fans for convex outlines and indexed lists for the
// rest; the area covered is the same).
std::vector<UiVertex> Triangulate(const std::vector<Point>& polygon) {
  std::vector<UiVertex> out;
  if (polygon.size() < 3) {
    return out;
  }
  out.reserve((polygon.size() - 2) * 3);
  float area = 0.0f;
  for (size_t i = 0; i < polygon.size(); ++i) {
    const Point& a = polygon[i];
    const Point& b = polygon[(i + 1) % polygon.size()];
    area += a.x * b.y - b.x * a.y;
  }
  const float winding = area >= 0.0f ? 1.0f : -1.0f;
  std::vector<size_t> left(polygon.size());
  for (size_t i = 0; i < left.size(); ++i) {
    left[i] = i;
  }
  size_t guard = left.size() * left.size();
  while (left.size() > 3 && guard-- > 0) {
    bool clipped = false;
    for (size_t i = 0; i < left.size(); ++i) {
      const size_t prev = left[(i + left.size() - 1) % left.size()];
      const size_t at = left[i];
      const size_t next = left[(i + 1) % left.size()];
      const Point& a = polygon[prev];
      const Point& b = polygon[at];
      const Point& c = polygon[next];
      if (Cross(a, b, c) * winding <= 0.0f) {
        continue;  // a reflex corner
      }
      bool ear = true;
      for (const size_t other : left) {
        if (other != prev && other != at && other != next && Inside(polygon[other], a, b, c)) {
          ear = false;
          break;
        }
      }
      if (!ear) {
        continue;
      }
      out.push_back(Corner(a.x, a.y, 0.0f, 0.0f));
      out.push_back(Corner(b.x, b.y, 0.0f, 0.0f));
      out.push_back(Corner(c.x, c.y, 0.0f, 0.0f));
      left.erase(left.begin() + static_cast<std::ptrdiff_t>(i));
      clipped = true;
      break;
    }
    if (!clipped) {
      break;  // not a simple polygon: what is left is dropped
    }
  }
  if (left.size() == 3) {
    for (const size_t index : left) {
      out.push_back(Corner(polygon[index].x, polygon[index].y, 0.0f, 0.0f));
    }
  }
  return out;
}

// A solid colour draw of the triangles (PS 0: SolidColor times the colour factor).
void AddSolid(const DrawState& state, uint32_t colour, std::vector<UiVertex>&& triangles) {
  if (triangles.empty()) {
    return;
  }
  UiDraw draw = MakeDraw(state, UiProgram::kSolid);
  ColourToFloat4(colour, draw.constants.ps[0]);
  draw.vertices = std::move(triangles);
  AddDraw(std::move(draw));
}

// A figure's stroke as xuiShapeBuildStroke_826E57C8 builds its triangle strip (docs/re/ui.md 6.2): each segment of the
// outline widened by the width along its left normal, and at each corner where two segments meet the triangle the strip
// makes between them (the corner, the end of the one segment's offset edge and the start of the next's), which bevels
// the outer side of the corner. A closed outline's strip ends with the corner at its first point; an open one's draws
// one triangle less, without it.
std::vector<UiVertex> StrokeTriangles(const std::vector<Point>& outline, float strokeWidth, bool closed) {
  std::vector<UiVertex> triangles;
  const size_t segments = closed ? outline.size() : outline.size() - 1;
  std::vector<Point> offsets;
  std::vector<size_t> starts;
  for (size_t i = 0; i < segments; ++i) {
    const Point& a = outline[i];
    const Point& b = outline[(i + 1) % outline.size()];
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.0f) {
      continue;
    }
    const Point offset{dy / length * strokeWidth, -dx / length * strokeWidth};
    const Point c{b.x + offset.x, b.y + offset.y}, d{a.x + offset.x, a.y + offset.y};
    for (const Point& p : {a, b, c, a, c, d}) {
      triangles.push_back(Corner(p.x, p.y, 0.0f, 0.0f));
    }
    offsets.push_back(offset);
    starts.push_back(i);
  }
  const auto join = [&](size_t before, size_t after) {
    const Point& corner = outline[starts[after]];
    for (const Point& p : {corner, Point{corner.x + offsets[before].x, corner.y + offsets[before].y}, Point{corner.x + offsets[after].x, corner.y + offsets[after].y}}) {
      triangles.push_back(Corner(p.x, p.y, 0.0f, 0.0f));
    }
  };
  for (size_t i = 1; i < offsets.size(); ++i) {
    join(i - 1, i);
  }
  if (closed && offsets.size() > 1) {
    join(offsets.size() - 1, 0);
  }
  return triangles;
}

// A texture fill's texture coordinate of a point (x, y) of the figure, as Xui::FillProperty::GetFillXForm (826BFA30)
// maps the element onto the brush for its TransformVersion. Version 1 (UpdateXFormV1, 826BF528): rotated, then scaled
// by the fill's scale over the texture's size, the element's middle on the texture's middle, the translation in element
// sizes. Version 0 (UpdateXFormV0, 826BF6F0): scaled and rotated about the element's middle, then over the texture's
// size, the translation in texture coordinates. The brush repeats.
struct FillTransform {
  uint32_t version = 0;
  float scale[2] = {1.0f, 1.0f};
  float translation[2] = {0.0f, 0.0f};
  float cosine = 1.0f;
  float sine = 0.0f;
  float width = 0.0f, height = 0.0f;                // the element's
  float textureWidth = 1.0f, textureHeight = 1.0f;  // the brush's

  // (x, y) by the row vector convention XUI's matrices use: rotated about the origin by RotationZ.
  void Rotate(float& x, float& y) const {
    const float rx = x * cosine - y * sine;
    y = x * sine + y * cosine;
    x = rx;
  }

  void Map(float x, float y, float* u, float* v) const {
    if (version == 1) {
      const auto linear = [&](float px, float py, float* ox, float* oy) {
        Rotate(px, py);
        *ox = px * scale[0] / textureWidth;
        *oy = py * scale[1] / textureHeight;
      };
      float cx = 0.0f, cy = 0.0f, ax = 0.0f, ay = 0.0f, bx = 0.0f, by = 0.0f, px = 0.0f, py = 0.0f;
      linear(width, height, &cx, &cy);
      linear(width, 0.0f, &ax, &ay);
      linear(0.0f, height, &bx, &by);
      linear(x, y, &px, &py);
      *u = px - (cx * 0.5f - 0.5f) + ax * translation[0] + bx * translation[1];
      *v = py - (cy * 0.5f - 0.5f) + ay * translation[0] + by * translation[1];
      return;
    }
    float px = (x - width * 0.5f) * scale[0];
    float py = (y - height * 0.5f) * scale[1];
    Rotate(px, py);
    *u = (px + width * 0.5f) / textureWidth + translation[0];
    *v = (py + height * 0.5f) / textureHeight + translation[1];
  }
};

// A figure's texture fill (FillType 4): the fill's texture over the outline's triangles, repeating, its coordinates as
// FillTransform maps them. A figure's path given in code (uiXuiFigureSetPath) is the fill's TextureFileName.
void AddTextureFill(const Element* element, const Value* fill, const std::vector<Point>& outline, const DrawState& state) {
  const Value* file = Find(fill->object, u"TextureFileName");
  if (file == nullptr || file->type != ValueType::String || file->text.empty()) {
    return;
  }
  const render::TextureId texture = TextureOf(file->text);
  FillTransform map;
  if (!texture || !TextureSize(texture, &map.textureWidth, &map.textureHeight)) {
    return;
  }
  const Value* version = Find(fill->object, u"TransformVersion");
  const Value* scale = Find(fill->object, u"Scale");
  const Value* translation = Find(fill->object, u"Translation");
  const Value* rotation = Find(fill->object, u"Rotation");
  map.version = version != nullptr ? version->word : 0;
  if (scale != nullptr) {
    map.scale[0] = scale->vector[0];
    map.scale[1] = scale->vector[1];
  }
  if (translation != nullptr) {
    map.translation[0] = translation->vector[0];
    map.translation[1] = translation->vector[1];
  }
  const float angle = rotation != nullptr ? rotation->number * ml::kDegreesToRadians : 0.0f;
  map.cosine = std::cos(angle);
  map.sine = std::sin(angle);
  map.width = element->width;
  map.height = element->height;
  std::vector<UiVertex> triangles = Triangulate(outline);
  for (UiVertex& vertex : triangles) {
    map.Map(vertex.position[0], vertex.position[1], &vertex.uv[0], &vertex.uv[1]);
  }
  AddTextured(state, texture, std::move(triangles), render::kLinearWrap);
}

// XuiFigure: its fill (a solid or a texture brush; gradient brushes are not drawn yet), then its stroke
// (StrokeTriangles; none below a width of 1).
void DrawFigure(const Element* element, const DrawState& state) {
  std::vector<Point> outline = Outline(element);
  if (state.wideMode == WideMode::kBackdrop) {
    // A backdrop on a wide display (ui_wide.h): its outline grown over the display before it is filled, so a texture
    // fill runs on at its own scale and the stroke lies at the display's edges.
    for (Point& point : outline) {
      const std::array<float, 2> grown = WideGrowPoint({point.x, point.y}, element, state.transform, TheDrawing().room);
      point = {grown[0], grown[1]};
    }
  }
  const Value* fill = Find(element->objects, u"Fill");
  const Value* fillType = fill != nullptr ? Find(fill->object, u"FillType") : nullptr;
  const uint32_t type = fillType != nullptr ? fillType->word : kFillSolid;
  if (type == kFillSolid) {
    const Value* colour = fill != nullptr ? Find(fill->object, u"FillColor") : nullptr;
    AddSolid(state, colour != nullptr ? colour->word : kDefaultFill, Triangulate(outline));
  } else if (type == kFillTexture && fill != nullptr) {
    AddTextureFill(element, fill, outline, state);
  } else if (type != kFillNone && FirstTime("fill type " + std::to_string(type))) {
    platform::LogInfo("ui: figure fills of type {} (gradients) are not drawn yet", type);
  }

  const Value* stroke = Find(element->objects, u"Stroke");
  const Value* width = stroke != nullptr ? Find(stroke->object, u"StrokeWidth") : nullptr;
  const float strokeWidth = width != nullptr ? width->number : 0.0f;
  if (strokeWidth < 1.0f || outline.size() < 2) {
    return;
  }
  const Value* strokeColour = Find(stroke->object, u"StrokeColor");
  const bool closed = WordProp(element, u"Closed", 1) != 0;
  AddSolid(state, strokeColour != nullptr ? strokeColour->word : kDefaultStroke, StrokeTriangles(outline, strokeWidth, closed));
}

// ---------------------------------------------------------------------------------------------------------------------
// Images and nine grids
// ---------------------------------------------------------------------------------------------------------------------

// A textured draw (PS 1: the texture times the colour factor), clamped and linear as sampler flags 10 set it (a
// figure's texture fill repeats). The coordinates come as shares of the picture and go out as shares of the texture
// held (PictureSidesOf); a repeating fill's stay as they are, since the card can only repeat the whole texture.
void AddTextured(const DrawState& state, render::TextureId texture, std::vector<UiVertex>&& triangles, render::Sampling sampling) {
  if (triangles.empty()) {
    return;
  }
  if (sampling.u == render::Address::kClampToEdge && sampling.v == render::Address::kClampToEdge) {
    const PictureSides sides = PictureSidesOf(texture);
    for (UiVertex& vertex : triangles) {
      vertex.uv[0] = sides.across.At(vertex.uv[0]);
      vertex.uv[1] = sides.down.At(vertex.uv[1]);
    }
  }
  UiDraw draw = MakeDraw(state, UiProgram::kImage);
  draw.textures[0] = {texture, 0, sampling};
  draw.vertices = std::move(triangles);
  AddDraw(std::move(draw));
}

// Where an image draws in its element's box (left, top, right, bottom) and the texture coordinates of those corners.
struct ImageRect {
  float x0, y0, x1, y1;
  float u0, v0, u1, v1;
};

// The rectangle XUI fills with an image's texture brush for its size mode (Xui___ComputeBrushXFormForObject_826D0540,
// the rectangle it returns and the brush's mapping). A texture drawn at its own size never reaches past its edges: the
// rectangle is cut to the element's box, so the texture is only ever sampled inside it. (Drawn over the whole box, a
// small texture's edge texels were smeared across the rest by the clamp: the loading border's lines and blocks.)
ImageRect ImageRectFor(uint32_t mode, float w, float h, float tw, float th) {
  if ((mode & kSizeAuto) != 0) {
    return {0.0f, 0.0f, tw, th, 0.0f, 0.0f, 1.0f, 1.0f};
  }
  if ((mode & kSizeCentre) != 0) {
    const float left = (w - tw) * 0.5f, top = (h - th) * 0.5f;
    const float x0 = std::max(left, 0.0f), y0 = std::max(top, 0.0f), x1 = std::min(left + tw, w), y1 = std::min(top + th, h);
    return {x0, y0, x1, y1, (x0 - left) / tw, (y0 - top) / th, (x1 - left) / tw, (y1 - top) / th};
  }
  if ((mode & kSizeStretch) != 0) {
    return {0.0f, 0.0f, w, h, 0.0f, 0.0f, 1.0f, 1.0f};
  }
  if ((mode & (kSizeKeepAspect | kSizeKeepAspectCentre)) != 0) {
    const float fit = std::min(w / tw, h / th);
    const float fw = tw * fit, fh = th * fit;
    const bool centre = (mode & kSizeKeepAspectCentre) != 0;
    const float x0 = centre ? (w - fw) * 0.5f : 0.0f, y0 = centre ? (h - fh) * 0.5f : 0.0f;
    return {x0, y0, x0 + fw, y0 + fh, 0.0f, 0.0f, 1.0f, 1.0f};
  }
  const float x1 = std::min(w, tw), y1 = std::min(h, th);
  return {0.0f, 0.0f, x1, y1, 0.0f, 0.0f, x1 / tw, y1 / th};
}

// XuiImage and XuiImagePresenter: a texture in the element's box by its size mode, the positions moved back by XUI's
// half pixel.
void DrawImageTexture(const Element* element, render::TextureId texture, const DrawState& state) {
  float tw = 0.0f, th = 0.0f;
  if (!TextureSize(texture, &tw, &th)) {
    return;
  }
  const ImageRect r = ImageRectFor(WordProp(element, u"SizeMode", 0), element->width, element->height, tw, th);
  if (r.x1 <= r.x0 || r.y1 <= r.y0) {
    return;
  }
  std::vector<UiVertex> quad;
  AddQuad(quad, r.x0 - kHalfPixel, r.y0 - kHalfPixel, r.x1 - kHalfPixel, r.y1 - kHalfPixel, r.u0, r.v0, r.u1, r.v1);
  AddTextured(state, texture, std::move(quad));
}

// The texture of an image path drawn (DrawImageTexture).
void DrawImage(const Element* element, std::u16string_view path, const DrawState& state) {
  if (!path.empty()) {
    DrawImageTexture(element, TextureOf(path), state);
  }
}

// XuiNineGrid: its texture cut by the four insets (texels) into a 3 x 3 grid over the element's box, the corners kept
// at their size and the edges and centre stretched (the centre left out with NoCenter).
void DrawNineGrid(const Element* element, const DrawState& state) {
  const NamedValue* file = FindValue(element, u"TextureFileName");
  if (file == nullptr || file->text.empty()) {
    return;
  }
  const render::TextureId texture = TextureOf(file->text);
  float tw = 0.0f, th = 0.0f;
  if (!TextureSize(texture, &tw, &th)) {
    return;
  }
  const float l = static_cast<float>(WordProp(element, u"LeftOffset", 0)), t = static_cast<float>(WordProp(element, u"TopOffset", 0));
  const float r = static_cast<float>(WordProp(element, u"RightOffset", 0)), b = static_cast<float>(WordProp(element, u"BottomOffset", 0));
  const bool noCentre = WordProp(element, u"NoCenter", 0) != 0;
  const float xs[4] = {0.0f, l, element->width - r, element->width};
  const float ys[4] = {0.0f, t, element->height - b, element->height};
  const float us[4] = {0.0f, l / tw, (tw - r) / tw, 1.0f};
  const float vs[4] = {0.0f, t / th, (th - b) / th, 1.0f};
  std::vector<UiVertex> triangles;
  for (int row = 0; row < 3; ++row) {
    for (int column = 0; column < 3; ++column) {
      if ((noCentre && row == 1 && column == 1) || xs[column + 1] <= xs[column] || ys[row + 1] <= ys[row]) {
        continue;
      }
      AddQuad(triangles, xs[column] - kHalfPixel, ys[row] - kHalfPixel, xs[column + 1] - kHalfPixel, ys[row + 1] - kHalfPixel, us[column], vs[row], us[column + 1], vs[row + 1]);
    }
  }
  AddTextured(state, texture, std::move(triangles));
}

// XuiVideo: its player's latest picture stretched over the element's box through XuiVideo's own shader pair (BT.709 for
// pictures taller than 576 lines), its three planes as the player's stream textures, times the colour factor (the
// video shaders' c0). Nothing before the player has shown a picture. A video over the whole canvas filled the console's
// screen, so it covers the screen here too: black bars where the display is wider or narrower than the canvas.
void DrawVideo(const Element* element, const DrawState& state) {
  render::MoviePlanes planes;
  if (element->videoPlayer == nullptr || !render::renderMovieGetPlanes(element->videoPlayer, &planes)) {
    return;
  }
  UiDraw draw = MakeDraw(state, planes.height > kStandardDefinitionLines ? UiProgram::kVideo709 : UiProgram::kVideo601);
  ColourToFloat4(state.colourFactor, draw.constants.ps[0]);
  draw.textures[0] = {planes.y, 0, render::kLinearClamp};
  draw.textures[1] = {planes.cb, 0, render::kLinearClamp};
  draw.textures[2] = {planes.cr, 0, render::kLinearClamp};
  AddQuad(draw.vertices, -kHalfPixel, -kHalfPixel, element->width - kHalfPixel, element->height - kHalfPixel, 0.0f, 0.0f, 1.0f, 1.0f);
  render::ui::MeasureExtent(&draw);
  draw.covers_screen = !TheDrawing().offscreen && render::ui::CoversCanvas(draw);
  AddDraw(std::move(draw));
}

// ---------------------------------------------------------------------------------------------------------------------
// Texts
// ---------------------------------------------------------------------------------------------------------------------

// The source data a presenter asks of its control (XM_GET_SOURCE_TEXT or XM_GET_SOURCE_IMAGE), the first control above
// it: a visual's presenters present the control the visual belongs to. Its DataAssociation picks which of the control's
// sources; an item control of a list asks the list's class for its item's (ui_lists.cpp), whose text starts with its
// characters. False when nothing answers. The presenters of a list's own visual do not ask the list, whose class only
// answers for its items.
bool AskSource(const Element* presenter, uint32_t id, uiXuiSourceData_s* data) {
  Element* control = presenter->parent;
  while (control != nullptr && !ElementIsA(control, BuiltIn(BuiltInKind::kControl))) {
    control = control->parent;
  }
  if (control == nullptr || ElementIsA(control, BuiltIn(BuiltInKind::kList))) {
    return false;
  }
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, id);
  uiXuiMessageExtra(&msg, data, sizeof(*data));
  data->index = static_cast<int32_t>(WordProp(presenter, u"DataAssociation", 0));
  Send(control, &msg);
  return msg.handled != 0;
}

void DrawOwn(const Element* element, const DrawState& state);

// Where an element's origin lies on the canvas.
ml::mlMtx44 CanvasTransform(const Element* element) {
  ml::mlMtx44 world{};
  uiXuiElementGetFullXForm(element->Outer(), &world);
  return MultiplyMatrices(world, TheDrawing().dc->view);
}

// The middle of an element's box on the canvas.
Point MiddleOf(const Element* element) {
  const ml::mlMtx44 m = CanvasTransform(element);
  const float x = element->width * 0.5f, y = element->height * 0.5f;
  return {x * m.m[0][0] + y * m.m[1][0] + m.m[3][0], x * m.m[0][1] + y * m.m[1][1] + m.m[3][1]};
}

// An element and all it holds drawn again where `state` puts it, moved by `step` on the canvas.
void DrawMoved(const Element* element, const Point& step, const DrawState& state) {
  if (!element->shown) {
    return;
  }
  DrawState moved = state;
  const uint32_t alpha = static_cast<uint32_t>(std::lround(static_cast<float>(state.colourFactor >> 24) * std::clamp(element->opacity, 0.0f, 1.0f)));
  moved.colourFactor = (state.colourFactor & 0x00FFFFFFu) | (alpha << 24);
  moved.transform = CanvasTransform(element);
  moved.transform.m[3][0] += step.x;
  moved.transform.m[3][1] += step.y;
  DrawOwn(element, moved);
  for (const Element* const child : element->children) {
    DrawMoved(child, step, moved);
  }
}

// Every element round a presenter: its parent's children and theirs.
template <typename Visit>
void VisitAround(const Element* presenter, const Visit& visit) {
  for (const Element* const sibling : presenter->parent->children) {
    visit(sibling);
    for (const Element* const child : sibling->children) {
      visit(child);
    }
  }
}

// A source image's cells (uiXuiSourceCells_s) one column on from its presenter, by as much as the column before it is away:
// the square the presenter lies over, the nearest smaller element to its middle, is drawn again there and holds them.
void DrawCells(const Element* presenter, const uiXuiSourceCells_s& cells, const DrawState& state) {
  constexpr float kNear = 0.3f;    // how far the square may lie from the presenter's middle, in the presenter's side
  constexpr float kBorder = 0.13f;  // the square's own border, in its side
  constexpr float kGap = 0.05f;     // between two cells
  constexpr float kLine = 0.035f;   // an empty cell's outline
  constexpr uint32_t kLineColour = 0xFFC8F6FF;  // the light border of the game's squares
  const uint32_t column = WordProp(presenter, u"DataAssociation", 0);
  const Point middle = MiddleOf(presenter);
  const Element* before = nullptr;
  const Element* square = nullptr;
  float nearest = std::min(presenter->width, presenter->height) * kNear;
  VisitAround(presenter, [&](const Element* element) {
    if (ElementIsA(element, BuiltIn(BuiltInKind::kImagePresenter)) && WordProp(element, u"DataAssociation", 0) + 1 == column) {
      before = element;
    }
    const Point at = MiddleOf(element);
    const float distance = std::hypot(at.x - middle.x, at.y - middle.y);
    if (element != presenter && element->width > 0.0f && element->height > 0.0f && element->width * element->height < presenter->width * presenter->height && distance < nearest) {
      square = element;
      nearest = distance;
    }
  });
  if (before == nullptr || square == nullptr) {
    if (FirstTime("cells")) {
      platform::LogWarn("ui: the cells after column {} have no square to stand in", column);
    }
    return;
  }
  const Point last = MiddleOf(before);
  const Point step{middle.x - last.x, middle.y - last.y};
  DrawMoved(square, step, state);

  DrawState at = state;
  at.transform = CanvasTransform(square);
  at.transform.m[3][0] += step.x;
  at.transform.m[3][1] += step.y;
  const auto fill = [&](float x0, float y0, float x1, float y1, uint32_t colour) {
    std::vector<UiVertex> quad;
    AddQuad(quad, x0 - kHalfPixel, y0 - kHalfPixel, x1 - kHalfPixel, y1 - kHalfPixel, 0.0f, 0.0f, 1.0f, 1.0f);
    AddSolid(at, colour, std::move(quad));
  };
  const float side = std::min(square->width, square->height);
  const float border = side * kBorder, gap = side * kGap, line = std::max(side * kLine, 1.0f);
  const float across = std::ceil(std::sqrt(static_cast<float>(cells.stripes.size())));
  const float width = (square->width - border * 2.0f - gap * (across - 1.0f)) / across;
  const float height = (square->height - border * 2.0f - gap * (across - 1.0f)) / across;
  for (size_t i = 0; i < cells.stripes.size(); ++i) {
    const float x = border + static_cast<float>(i % static_cast<size_t>(across)) * (width + gap);
    const float y = border + static_cast<float>(i / static_cast<size_t>(across)) * (height + gap);
    const std::vector<uint32_t>& stripes = cells.stripes[i];
    if (stripes.empty()) {
      fill(x, y, x + width, y + line, kLineColour);
      fill(x, y + height - line, x + width, y + height, kLineColour);
      fill(x, y + line, x + line, y + height - line, kLineColour);
      fill(x + width - line, y + line, x + width, y + height - line, kLineColour);
      continue;
    }
    const float stripe = height / static_cast<float>(stripes.size());  // one above the other: the page shows a square narrow
    for (size_t s = 0; s < stripes.size(); ++s) {
      fill(x, y + stripe * static_cast<float>(s), x + width, y + stripe * static_cast<float>(s + 1), stripes[s]);
    }
  }
}

// What an element draws of itself, by the drawing class it is.
void DrawOwn(const Element* element, const DrawState& state) {
  if ((state.colourFactor >> 24) == 0) {
    return;
  }
  if (ElementIsA(element, BuiltIn(BuiltInKind::kFigure))) {
    DrawFigure(element, state);
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kImage))) {
    DrawImage(element, element->imagePath, state);
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kNineGrid))) {
    DrawNineGrid(element, state);
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kVideo))) {
    DrawVideo(element, state);
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kText))) {
    DrawText(element, element->text, state);
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kTextPresenter))) {
    uiXuiSourceData_s data{};
    if (AskSource(element, kXmGetSourceText, &data) && data.text.get() != nullptr) {
      DrawText(element, static_cast<const char16_t*>(data.text.get()), state);
    }
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kImagePresenter))) {
    // The control's image: its brush when it hands one out (a texture the game draws into), else its path.
    uiXuiSourceData_s data{};
    if (AskSource(element, kXmGetSourceImage, &data)) {
      if (data.brush != 0) {
        DrawImageTexture(element, BrushTexture(data.brush), state);
      } else if (data.image.get() != nullptr) {
        DrawImage(element, data.image.get(), state);
      }
      if (data.cells != nullptr) {
        DrawCells(element, *data.cells, state);
      }
    }
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kHtmlPresenter))) {
    DrawHtmlPresenter(element, state);
  } else if (ElementIsA(element, BuiltIn(BuiltInKind::kHtmlElement))) {
    DrawHtmlElement(element, state);
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Shared with ui_text.cpp
// ---------------------------------------------------------------------------------------------------------------------

const DrawTarget& CurrentDrawTarget() {
  return TheDrawing().target;
}

UiDraw MakeDraw(const DrawState& state, UiProgram program) {
  const DrawTarget& target = CurrentDrawTarget();
  UiDraw draw;
  draw.program = program;
  draw.blend = BlendOf(state.blendMode);
  draw.scene = state.scene;
  draw.scene_around = state.sceneAround;
  draw.placed_over_world = state.overWorld;
  render::ui::UiConstants& c = draw.constants;
  if (program != UiProgram::kGlyph && program != UiProgram::kIcon) {
    // WorldViewProj: (transform * Pz) transposed, Pz the identity but for w += 0.001 z.
    ml::mlMtx44 m = state.transform;
    for (int row = 0; row < 4; ++row) {
      m.m[row][3] += m.m[row][2] * kPerspective;
    }
    for (int row = 0; row < 4; ++row) {
      for (int column = 0; column < 4; ++column) {
        c.vs[row][column] = m.m[column][row];
      }
    }
    // InvViewport: x' = 2(X - Lw) / W - w, y' = -2(Y - Tw) / H + w, z' = 0, w' = w over the target's rectangle (left
    // L, top T, its size W by H; the whole canvas but for a scene drawn into its texture).
    c.vs[4][0] = 2.0f / target.width;
    c.vs[4][3] = -1.0f - 2.0f * target.left / target.width;
    c.vs[5][1] = -2.0f / target.height;
    c.vs[5][3] = 1.0f + 2.0f * target.top / target.height;
    c.vs[7][3] = 1.0f;
  }
  ColourToFloat4(state.colourFactor, c.ps[1]);
  if (state.clipping) {
    std::memcpy(c.clip_planes, state.clipPlanes, sizeof(c.clip_planes));
  } else {
    for (auto& plane : c.clip_planes) {
      plane[3] = 1.0f;  // no clipping: every point is inside
    }
  }
  c.target[2] = 1.0f / target.width;
  c.target[3] = -1.0f / target.height;
  return draw;
}

void AddDraw(UiDraw&& draw) {
  Drawing& drawing = TheDrawing();
  if (drawing.dc == nullptr || draw.vertices.empty()) {
    return;
  }
  if (drawing.draws.empty() && !drawing.offscreen) {
    drawing.draws.reserve(drawing.lastDraws);
  }
  if (!drawing.stack.empty()) {
    const DrawState& state = drawing.stack.back();
    if (state.wideMode != WideMode::kNone && !WideAdjust(&draw, state.wideMode, state.wideFrame, drawing.room) && FirstTime("wide program " + std::to_string(static_cast<int>(draw.program)))) {
      platform::LogInfo("ui: a draw of program {} under a wide border is left on the canvas", static_cast<int>(draw.program));
    }
    draw.wide_layout = state.wideGroup || state.wideMode == WideMode::kCover || state.wideMode == WideMode::kBackdrop;
  }
  render::ui::MeasureExtent(&draw);
  drawing.draws.push_back(std::move(draw));
}

void ColourToFloat4(uint32_t argb, float out[4]) {
  out[0] = static_cast<float>((argb >> 16) & 0xFF) / 255.0f;
  out[1] = static_cast<float>((argb >> 8) & 0xFF) / 255.0f;
  out[2] = static_cast<float>(argb & 0xFF) / 255.0f;
  out[3] = static_cast<float>(argb >> 24) / 255.0f;
}

uint32_t ModulateColour(uint32_t argb, uint32_t factor) {
  uint32_t out = 0;
  for (int shift = 0; shift < 32; shift += 8) {
    const uint32_t a = (argb >> shift) & 0xFF;
    const uint32_t b = (factor >> shift) & 0xFF;
    out |= ((a * b + 127) / 255) << shift;
  }
  return out;
}

float FloatProp(const Element* element, std::u16string_view name, float fallback) {
  const NamedValue* value = FindValue(element, name);
  return value != nullptr ? value->value.floatValue : fallback;
}

uint32_t WordProp(const Element* element, std::u16string_view name, uint32_t fallback) {
  const NamedValue* value = FindValue(element, name);
  return value != nullptr ? value->value.value : fallback;
}

// ---------------------------------------------------------------------------------------------------------------------
// The device context's frame and the render walk
// ---------------------------------------------------------------------------------------------------------------------

void DrawBegin(uiXuiRenderDc_s* dc) {
  Drawing& drawing = TheDrawing();
  drawing.dc = dc;
  drawing.draws.clear();
  drawing.stack.clear();
  drawing.scenes = 0;
  drawing.target = DrawTarget{};
  drawing.offscreen = false;
  drawing.room = WideRoom(render::renderDeviceDisplayAspect());
}

void DrawBeginOffscreen(uiXuiRenderDc_s* dc, float left, float top, float width, float height) {
  DrawBegin(dc);
  Drawing& drawing = TheDrawing();
  drawing.target = DrawTarget{left, top, std::max(width, 1.0f), std::max(height, 1.0f)};
  drawing.offscreen = true;
  drawing.room = {0.0f, 0.0f};
}

void DrawEnd(uiXuiRenderDc_s* dc) {
  Drawing& drawing = TheDrawing();
  if (drawing.dc != dc) {
    return;
  }
  drawing.dc = nullptr;
  drawing.stack.clear();
  if (drawing.draws.empty()) {
    return;
  }
  const size_t made = drawing.draws.size();
  auto work = std::make_shared<render::ui::UiWork>();
  work->draws = std::move(drawing.draws);
  drawing.draws.clear();
  if (drawing.offscreen) {
    work->full_width = true;
    render::renderCommandBufferAdd(render::renderGetDevice(), std::move(work));
    return;
  }
  drawing.lastDraws = made;
  render::renderDeviceAddToFrame(render::PassId::kUi, render::View{}, {std::move(work)});
}

namespace {

// The user clip planes of an element that clips its children (ClipChildren, flags bit 12, docs/re/ui.md 3.3): its
// rect's corners (-0.5, -0.5), (w, -0.5), (w, h) and (-0.5, h) taken to clip space as the element's own draws take a
// point (WorldViewProj, then InvViewport, as UiPosVS does), and through each pair of neighbouring corners the plane
// (a, b, 0, d) whose positive side holds the rect. Lines through homogeneous points, so a rotated or perspective element
// clips as the console's clip planes did.
void SetClipPlanes(const Element* element, DrawState* state) {
  const render::ui::UiConstants c = MakeDraw(*state, UiProgram::kSolid).constants;
  const float right = element->width;
  const float bottom = element->height;
  const float corners[4][2] = {{-0.5f, -0.5f}, {right, -0.5f}, {right, bottom}, {-0.5f, bottom}};
  float clip[4][3];
  for (int i = 0; i < 4; ++i) {
    const float px = corners[i][0];
    const float py = corners[i][1];
    const float x = px * c.vs[0][0] + py * c.vs[0][1] + c.vs[0][3];
    const float y = px * c.vs[1][0] + py * c.vs[1][1] + c.vs[1][3];
    const float w = px * c.vs[3][0] + py * c.vs[3][1] + c.vs[3][3];
    for (int row = 0; row < 3; ++row) {
      const int vsRow = row == 2 ? 7 : 4 + row;
      clip[i][row] = x * c.vs[vsRow][0] + y * c.vs[vsRow][1] + w * c.vs[vsRow][3];
    }
  }
  for (int i = 0; i < 4; ++i) {
    const float* p = clip[i];
    const float* q = clip[(i + 1) % 4];
    const float* inside = clip[(i + 2) % 4];
    float line[3] = {p[1] * q[2] - p[2] * q[1], p[2] * q[0] - p[0] * q[2], p[0] * q[1] - p[1] * q[0]};
    if (line[0] * inside[0] + line[1] * inside[1] + line[2] * inside[2] < 0.0f) {
      for (float& term : line) {
        term = -term;
      }
    }
    state->clipPlanes[i][0] = line[0];
    state->clipPlanes[i][1] = line[1];
    state->clipPlanes[i][2] = 0.0f;
    state->clipPlanes[i][3] = line[2];
  }
  state->clipping = true;
}

// The wide layout's state for an element (ui_wide.h): a visual laid out over the whole display marks its walk, each of
// its border groups takes its frame as it is posed now, every element under one takes how its draws are laid out, and
// the visual's covering picture is scaled over the display.
void WideLayout(const Element* element, DrawState* state) {
  if (state->wideVisual == nullptr && IsWideVisual(element)) {
    state->wideVisual = element;
    return;
  }
  if (!state->wideGroup) {
    state->wideMode = WideMode::kNone;
  }
  if (state->wideVisual != nullptr && element->parent == state->wideVisual) {
    switch (WideChildOf(state->wideVisual, element)) {
      case WideChild::kPieces:
        state->wideGroup = true;
        state->wideFrame = WideFrameOf(element, state->transform, TheDrawing().room);
        break;
      case WideChild::kCover:
        state->wideMode = WideMode::kCover;
        state->wideFrame.part = {kCanvasWidth * 0.5f, kCanvasHeight * 0.5f};
        break;
      case WideChild::kNone:
        break;
    }
  }
  if (state->wideGroup) {
    state->wideMode = WideModeOf(element, state->transform);
  } else if (state->wideVisual == nullptr) {
    // A scene's own backdrop: a figure covering the canvas grows over the display, a picture filling a scene covers it.
    state->wideMode = WideSceneModeOf(element, state->transform);
    if (state->wideMode == WideMode::kCover) {
      state->wideFrame.part = {kCanvasWidth * 0.5f, kCanvasHeight * 0.5f};
    }
  }
}

// The copies a row of pins needs where the wide layout parted it (WideRowCopies): each the member's own drawing, moved
// on the canvas, drawn as it stands (not moved again) after the group's children.
void DrawWideRowCopies(const Element* group, const DrawState& state) {
  Drawing& drawing = TheDrawing();
  std::vector<const Element*> members;
  std::vector<ml::mlMtx44> transforms;
  for (const Element* child : group->children) {
    ml::mlMtx44 world{};
    uiXuiElementGetFullXForm(child->Outer(), &world);
    members.push_back(child);
    transforms.push_back(MultiplyMatrices(world, drawing.dc->view));
  }
  for (const WideRowCopy& copy : WideRowCopies(members, transforms, state.wideFrame)) {
    const size_t index = static_cast<size_t>(std::find(members.begin(), members.end(), copy.member) - members.begin());
    DrawState copied = state;
    const uint32_t alpha = static_cast<uint32_t>(std::lround(static_cast<float>(state.colourFactor >> 24) * std::clamp(copy.member->opacity, 0.0f, 1.0f)));
    copied.colourFactor = (state.colourFactor & 0x00FFFFFFu) | (alpha << 24);
    if (const uint32_t mode = WordProp(copy.member, u"BlendMode", 0); mode != 0) {
      copied.blendMode = mode;
    }
    copied.element = nullptr;  // moved: nothing may be placed under it
    copied.transform = transforms[index];
    copied.transform.m[3][0] += copy.offset[0];
    copied.transform.m[3][1] += copy.offset[1];
    copied.wideMode = WideMode::kNone;
    drawing.stack.push_back(copied);
    DrawOwn(copy.member, copied);
    drawing.stack.pop_back();
  }
}

}  // namespace

void RenderElement(Element* element, const uiXuiMessage_s* msg) {
  Drawing& drawing = TheDrawing();
  if (msg->id != kXmRender || drawing.dc == nullptr) {
    RenderChildren(element, msg);
    return;
  }
  // The state the element starts from: its parent's while the walk is inside a render, else the message's (the colour
  // factor and blend mode a render message carries to the scene it is sent to, uiBuildRenderMessage).
  DrawState state;
  if (!drawing.stack.empty()) {
    state = drawing.stack.back();
  } else {
    const auto* data = static_cast<const uiXuiRenderData_s*>(msg->data.get());
    state.colourFactor = data != nullptr ? data->colourFactor : 0xFFFFFFFFu;
    state.blendMode = data != nullptr ? data->blendMode : 1;
    state.scene = ++drawing.scenes;
  }
  // An element the game places over the 3D world is a scene of its own wherever it is in the tree, anchored in the
  // middle (render/ui/ui_placement.h), so that the rest of its scene keeps its own anchor.
  if (element->placedOverWorld && !state.overWorld) {
    state.scene = ++drawing.scenes;
    state.sceneAround = 0;
    state.overWorld = true;
  } else if (!drawing.stack.empty() && element->scene != nullptr && !state.overWorld) {
    // A scene nested in another (the HUD's clock, credits and button menu, each in its holder in ingame_all) is
    // anchored by where it lies itself, as a scene the UI system draws on its own is, so the clock keeps to the right
    // edge whether or not the credits show at the left.
    state.sceneAround = state.scene;
    state.scene = ++drawing.scenes;
  }
  const float opacity = std::clamp(element->opacity, 0.0f, 1.0f);
  const uint32_t alpha = static_cast<uint32_t>(std::lround(static_cast<float>(state.colourFactor >> 24) * opacity));
  state.colourFactor = (state.colourFactor & 0x00FFFFFFu) | (alpha << 24);
  // A test route waiting on a scene sees it drawn (platform_input_script.h): by its file and by its id.
  if (element->scene != nullptr && alpha != 0 && platform::input::InputScriptWatching()) {
    platform::input::InputScriptNote(platform::input::RouteSign::kScene, ToNarrow(element->scene->file));
    platform::input::InputScriptNote(platform::input::RouteSign::kScene, ToNarrow(element->id));
  }
  if (const uint32_t mode = WordProp(element, u"BlendMode", 0); mode != 0) {
    state.blendMode = mode;
  }
  // On the canvas its own transform is under its parent's, which the walk has just worked out.
  if (state.element != nullptr && state.element == element->parent) {
    state.transform = MultiplyMatrices(LocalTransform(element), state.transform);
  } else {
    state.transform = CanvasTransform(element);
  }
  state.element = element;
  if (WordProp(element, u"ClipChildren", 0) != 0) {
    SetClipPlanes(element, &state);
  }
  if (drawing.room[0] > 0.0f || drawing.room[1] > 0.0f) {
    WideLayout(element, &state);
  }

  drawing.stack.push_back(state);
  DrawOwn(element, state);
  RenderChildren(element, msg);
  if (state.wideGroup) {
    DrawWideRowCopies(element, state);
  }
  drawing.stack.pop_back();
}

}  // namespace detip::native::ui::runtime
