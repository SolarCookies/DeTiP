#pragma once

// The UI pass's draws (ported from the old game's native renderer, ui_draw.h; docs/re/ui.md). Each UiDraw names the
// port of one of the game's UI shader pairs (shaders/render_ui.hlsl), carries its vertices and its constants, textures
// and state, and UiWork draws a list of them in order in the kUi pass.
//
// The game's own UI is drawn with these: the UI runtime (ui, ui_drawing.cpp and ui_text.cpp) makes them from the
// installed XUI scenes with the constants XUI's device context set. ImGui (overlay/overlay.h) is for our own tools.
// What changed from the old records: textures are TextureRefs (installed textures, targets), the blend and colour mask
// are a BlendState, and the old host picture program draws any TextureRef with the vertex colour.

#include <array>
#include <cstdint>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::ui {

// The shader pairs (render_ui.hlsl).
enum class UiProgram : uint8_t {
  kSolid,      // UiPosVS / UiSolidPS: XUI mode 1, PS 0
  kTexture,    // UiPosVS / UiTexturePS: XUI mode 1, PS 1 (texture brushes, linear gradients)
  kRadial,     // UiPosVS / UiRadialPS: XUI mode 1, PS 2
  kImage,      // UiPosUvVS / UiTexturePS: XUI mode 2, PS 1 (images, nine grids)
  kVideo601,   // UiPosUvVS / UiVideo601PS: XuiVideo
  kVideo709,   // UiPosUvVS / UiVideo709PS: XuiVideo, movies taller than 576 lines
  kGlyph,      // UiGlyphVS / UiGlyphPS: the font cache glyphs
  kIcon,       // UiIconVS / UiIconPS: the button icons in text
  kPicture,    // UiPictureVS / UiIconPS: a picture of our own placed as an XUI image, times the vertex colour
  kTwoTone,    // UiPosUvVS / UiTwoTonePS: the game's two tone colourise, for textures drawn into a texture it made
  kCount,
};

enum class UiTopology : uint8_t { kTriangles, kLines };

// The vertex every program reads (UiVertex in the shader).
struct UiVertex {
  float position[2];
  float uv[2];
  float extra[2];   // the glyphs' background texture coordinate
  float colour[4];  // the icons' and pictures' vertex colour
};
static_assert(sizeof(UiVertex) == 40, "UiVertex must match the shader's input layout");

// UiConstants (shaders/render_ui.hlsl), row for row.
struct UiConstants {
  float vs[12][4];
  float ps[8][4];
  float clip_planes[4][4];
  float target[4];  // x, y set when drawn (the horizontal scale, the anchor offset in clip x); zw half a canvas pixel in clip units
  float alpha_test[4];
  uint32_t flags[4];
  uint32_t texture_borders[3][4];  // x the border mode of s0, s1, s2 (frame::BorderMode), set when drawn
  float target_y[4];        // x, y set when drawn (the vertical scale, the anchor offset in clip y); zw unused
};
static_assert(sizeof(UiConstants) == 496, "UiConstants must match the shader's constant buffer");

// XUI lays the UI out on a 1280 x 720 canvas.
constexpr float kCanvasWidth = 1280.0f;
constexpr float kCanvasHeight = 720.0f;
constexpr float kCanvasAspect = kCanvasWidth / kCanvasHeight;

// The alpha test's compare as UiConstants::flags.x holds it (D3DCMPFUNC order, render_types.h Compare).
constexpr uint32_t AlphaCompare(Compare compare) { return uint32_t(compare); }

struct UiDraw {
  UiProgram program = UiProgram::kSolid;
  UiTopology topology = UiTopology::kTriangles;
  BlendState blend = kAlphaBlend;
  UiConstants constants{};
  TextureRef textures[3];        // s0..s2; none where unused
  bool scissor = false;          // the scissor is on (the icons in text): `scissor_rect` in canvas pixels
  int32_t scissor_rect[4] = {};  // left, top, right, bottom
  std::vector<UiVertex> vertices;  // a triangle list (or a line list)
  // Displays of another shape than 16:9 (ui_placement.h): the XUI scene the draw belongs to (numbered from 1 in the
  // pass, 0 outside any), and its extent on the 16:9 canvas in clip x (left, right) and clip y (bottom, top), the first
  // above the second when it has none. A scene is anchored as a whole.
  uint32_t scene = 0;
  uint32_t scene_around = 0;  // the scene that one is nested in, 0 for one on its own
  float extent[2] = {1.0f, -1.0f};
  float extent_y[2] = {1.0f, -1.0f};
  // The draw stood for the console's whole screen (a full screen movie): the whole target is made black just before it,
  // so where the display shows more than the 16:9 canvas there are black bars (at the sides of a wide window, above and
  // below a narrow one) and the picture keeps its shape, centred, with nothing drawn earlier showing around it.
  bool covers_screen = false;
  // The draw's scene is placed by the game over something in the 3D world (uiXuiElementSetPlacedOverWorld): it is
  // anchored in the middle on every display, the anchor the game's mapping from the 3D view's pixels assumes.
  bool placed_over_world = false;
  // The draw is laid out over the whole display by the UI runtime (the screen covering borders, ui/ui_wide.h): on
  // a display of another shape it is not held to the canvas, as it already reaches the screen's edges.
  bool wide_layout = false;
};

// Sets the draw's extent from its vertices, through the same arithmetic as its vertex shader (render_ui.hlsl).
void MeasureExtent(UiDraw* draw);

// Whether a measured draw covers the whole 16:9 canvas, as a full screen picture does (half a canvas pixel spare).
bool CoversCanvas(const UiDraw& draw);

// Draws the UI pass's draws in order, on the pass's targets.
class UiWork : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // ui_draw_frame.cpp

  std::vector<UiDraw> draws;
  // Drawn at the 16:9 canvas's own mapping over the whole target, neither scaled nor anchored: a scene rendered into
  // a texture, which must fill its rectangle exactly.
  bool full_width = false;
  float PlacementAspect(float display_aspect) const { return full_width ? kCanvasAspect : display_aspect; }
};

}  // namespace detip::native::render::ui
