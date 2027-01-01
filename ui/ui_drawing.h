#pragma once

// ui, drawing: how the runtime draws the element tree through the renderer's UI pass (render/ui/ui_draw.h), as
// XUI drew it through its device context (docs/re/ui.md sections 3, 4 and 6). Private to ui: ui_drawing.cpp has
// the device context's frame and the elements' own draws, ui_text.cpp the text.
//
// Every draw is made in canvas pixels: the device context's view is the identity at 1280 x 720 and its InvViewport
// maps the 1280 x 720 canvas to clip space, as on the console's 1280 x 720 back buffer. The renderer's UI pass then
// places the canvas on the frame whatever its size (ui_placement.h: narrowed and anchored on screens wider than 16:9).

#include <cstdint>
#include <string_view>

#include "ml/ml_types.h"
#include "render/ui/ui_draw.h"
#include "ui/ui_runtime.h"
#include "ui/ui_wide.h"

namespace detip::native::ui::runtime {

// The canvas XUI lays the UI out on (the console's back buffer).
inline constexpr float kCanvasWidth = render::ui::kCanvasWidth;
inline constexpr float kCanvasHeight = render::ui::kCanvasHeight;

// What an element draws with, XUI's device context state while it renders (xuiElementPushRenderState, docs/re/ui.md
// 3.3): its transform to the canvas (its full transform times the view), the colour factor (ARGB: the parent's, its
// alpha times the element's opacity) and the blend mode (6.8, 1 normal).
struct DrawState {
  const Element* element = nullptr;  // the element the state is of, null for the one a walk starts from
  ml::mlMtx44 transform{};           // that element's, to the canvas
  uint32_t colourFactor = 0xFFFFFFFFu;
  uint32_t blendMode = 1;
  uint32_t scene = 0;  // the top level scene the draws belong to, numbered from 1 in the pass (ui_placement.h)
  uint32_t sceneAround = 0;  // the scene that one is nested in, 0 for one on its own
  bool overWorld = false;  // inside an element placed over the 3D world: a scene of its own, anchored in the middle
  // The user clip planes in clip space while an element up the walk clips its children (ClipChildren, docs/re/ui.md
  // 3.3): four planes through that element's rect, each keeping what lies inside it. The nearest such element's planes
  // hold; the console set them for the element and put the previous ones back when the walk left it.
  bool clipping = false;
  float clipPlanes[4][4] = {};
  // The wide layout of the screen covering borders (ui_wide.h), on a display of another shape than 16:9: the visual being
  // laid out over the whole display, whether the element is under one of its border groups (its draws are not held to
  // the canvas, ui_placement.h), that group's frame, and how the element's own draws are laid out.
  const Element* wideVisual = nullptr;
  bool wideGroup = false;
  WideFrame wideFrame;
  WideMode wideMode = WideMode::kNone;
};

// The canvas rectangle the draws being made land on their target: the whole canvas for the UI pass; a scene's own
// rectangle while it is drawn into its texture (DrawBeginOffscreen), whose texture it fills, as the console drew the
// scene where it stands on its back buffer and resolved that rectangle into the texture (docs/re/ui.md 8.1).
struct DrawTarget {
  float left = 0.0f;
  float top = 0.0f;
  float width = kCanvasWidth;
  float height = kCanvasHeight;
};
const DrawTarget& CurrentDrawTarget();

// A draw of the program with the state's constants set as XUI set them for its draws: WorldViewProj (VS c0..c3, the
// transform times Pz, transposed), InvViewport (VS c4..c7, from the draw target), the colour factor (PS c1), the blend
// mode, the target's half pixel and the scene. The caller adds its vertices, textures and the rest of its constants.
render::ui::UiDraw MakeDraw(const DrawState& state, render::ui::UiProgram program);

// A draw kept for the pass in order (nothing without vertices).
void AddDraw(render::ui::UiDraw&& draw);

// ARGB (XUI's colour order) as a float4 of red, green, blue, alpha in 0 to 1.
void ColourToFloat4(uint32_t argb, float out[4]);

// The colour factor of a state applied to a colour: each channel times the factor's.
uint32_t ModulateColour(uint32_t argb, uint32_t factor);

// An element's own scalar property kept by name (ui_scene_data.cpp keeps those the runtime has no field for), or the
// fallback when it has none.
float FloatProp(const Element* element, std::u16string_view name, float fallback);
uint32_t WordProp(const Element* element, std::u16string_view name, uint32_t fallback);

// ui_text.cpp: a text element's or text presenter's text drawn in the element's box (XUI's text layout with the font
// renderer's metrics, docs/re/ui.md 7, docs/re/ui_style.md 2), through the font cache's glyph program.
void DrawText(const Element* element, std::u16string_view text, const DrawState& state);

// ui_html.cpp: whether a plain text's line may break before `ch`, the character before it `previous`, under the text's
// style (Xui::XUIFONT::IsBreakChar, over the html layout's table of characters that may not begin or end a line).
bool TextMayBreakBefore(char16_t ch, char16_t previous, uint32_t style);

// ui_text.cpp: the font as the html layout (ui_html.cpp) measures and draws it, XUI's XuiGetFontMetrics and
// XuiGetCharMetrics over the game's font renderer: the line height at a point size (0 without the font), and a
// character's A width (left), B width and advance, each in whole pixels.
struct TextCharMetrics {
  float left = 0.0f;
  float width = 0.0f;
  float advance = 0.0f;
};
float TextLineHeight(float pointSize);
TextCharMetrics MeasureChar(char16_t ch, float pointSize);

// ui_text.cpp: XUIFONT's line pitch at a point size (its height, the renderer's less the typeface's baseline adjust share
// of it, rounded up; XUIFONT::Init 826DBA48 and CalculateLineSpacing 826DDB50): a plain text's lines and an html text
// run's height (XuiMeasureText) step by it. 0 without the font.
int32_t TextLineSpacing(float pointSize);

// ui_render.cpp: the default typeface's baseline adjust as the game registered it (XuiRegisterTypeface), 0 before.
float TypefaceBaselineAdjust();

// ui_text.cpp: a run of characters drawn on one line from (x, top) in the element's space, the pen moved by each
// character's advance, the button icons (private use characters the game registered) as their textures. Nothing is
// drawn above clipTop or below clipBottom (each glyph cut there, as the font renderer cut glyphs to its clip rect).
void DrawTextRun(std::u16string_view text, float x, float top, float pointSize, uint32_t colour, bool dropShadow, float clipTop, float clipBottom, const DrawState& state);

}  // namespace detip::native::ui::runtime
