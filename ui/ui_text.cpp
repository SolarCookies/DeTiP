// ui, text: a text element's or text presenter's text laid out in its box and drawn with the font cache's glyph
// program (render_ui.hlsl UiGlyphVS / UiGlyphPS), as XUI laid text out with the game's font renderer's metrics and the
// font renderer drew it (docs/re/ui.md 7.1 to 7.5, docs/re/ui_style.md 2). The html layout (ui_html.cpp) measures and
// draws its runs through the same font: TextLineHeight, TextCharMetrics and DrawTextRun.
//
// The font. On the console the font renderer read the language's ABC metrics file and inflated each glyph out of the
// strike bitmap file into one 4 bit channel of a 1920 x 1920 cache texture as it was first drawn, at the strike's one
// size, then stretched. Natively the install traced each strike into a TrueType font (docs/native_fonts.md), and the
// font cache (game/fontcache) draws a glyph from it at the size it is shown, a whole number of screen pixels a line, into
// its atlas the first time that size of it is asked for. The face a character is drawn with is the language's
// (fontcacheTextFace, meta font 0's font for the character); its ABC records give every width, as on the console. A
// glyph's texels are drawn with the cache's own shader, the page as the cache texture: its one channel selected, the
// outline taps a strike pixel apart as they were a cache texel apart.
//
// The metrics (fontRendererGetFontMetrics, fontRendererGetCharMetrics): every width and the line height scaled by
// size * 4/3 / em (em the ABC head's ucXuiPointHeight, 34), each rounded as floor(v * scale + 0.3). A character's cell
// starts at the pen position plus its A width (rounded), and its glyph is placed as the strike placed it in the cell:
// the glyph's origin its A width (unrounded) left of the cell, its baseline the face's baseline below the top of the
// line. A plain text's pen moves on by A + B + C each rounded; the html layout takes the
// font renderer's advance, the sum rounded once (fontRendererGetCharMetrics).
//
// The button icons in text (docs/re/ui.md 7.6): a private use character the game registered (uiXuiRegisterTextIcon,
// from uiTextExpandIconTokens) is drawn as its texture, a square as tall as the run's line (35 when that is above 50),
// at the pen position; the font renderer measures every private use character 38 pixels wide.
//
// A plain text (XuiText, XuiTextPresenter) is laid out as XUI's own font object laid it out (Xui::XUIFONT, GetLine and
// DrawText): word wrapped to the element's width at the places XUI let a line break, unless its style asks for no wrap
// or a single line, vertically centred by its line count, and cut at the top and bottom of the element's box.
//
// A plain text's icons are drawn the same way, as tall as the text's box (its clip rect), 35 when that is above 50.
//
// Not the original's: a text with a name in it that must be whole (uiXuiTextKeepWhole, a mod's pinata) is set smaller where
// its box would cut it. Every other text is cut as XUI cut it.

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "game/fontcache/fontcache_atlas.h"
#include "game/fontcache/fontcache_library.h"
#include "game/render/render_device.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_htmltext_ida.h"
#include "platform/platform_input_script.h"
#include "ui/ui_drawing.h"

namespace detip::native::ui {

namespace runtime {

namespace {

using render::ui::UiDraw;
using render::ui::UiProgram;
using render::ui::UiVertex;

using fontcache::GlyphAtlas;

constexpr float kPageSize = static_cast<float>(GlyphAtlas::kPageSize);
constexpr float kPointsToPixels = 4.0f / 3.0f;  // 96 dpi (the renderer's Init) over 72 points an inch
constexpr double kRoundingBias = 0.3;           // the font renderer's rounding (0x82161788)
constexpr char16_t kPrivateUseFirst = 0xE000;   // the button icons in text (7.6)
constexpr char16_t kPrivateUseLast = 0xF8FE;
constexpr float kPrivateUseWidth = 38.0f;       // what the font renderer measures a private use character (0x82161790)
constexpr float kIconLargestClip = 50.0f;       // fontDrawChars: an icon is as tall as its clip rect up to this
constexpr float kIconFallbackSize = 35.0f;      // and this tall above it

// XUI's text defaults and style bits, as Xui::XUIFONT::DrawText (826DCBE0) and GetLine (826DC2D8) test them. The
// colour of a text or text presenter without a TextColor is opaque black (Xui::XuiTextCommon::GetDefaultTextColor,
// 826A0C30, the default both classes' property tables give).
constexpr float kDefaultPointSize = 14.0f;
constexpr uint32_t kDefaultTextColour = 0xFF000000u;
constexpr uint32_t kStyleDropShadow = 0x1;
constexpr uint32_t kStyleNoWrap = 0x10;         // a line too long for the box is cut there, the rest up to its line feed skipped
constexpr uint32_t kStyleSingleLine = 0x20;     // only the first line
constexpr uint32_t kStyleRight = 0x200;
constexpr uint32_t kStyleCentre = 0x400;
constexpr uint32_t kStyleVerticalCentre = 0x1000;
constexpr uint32_t kStyleEllipsis = 0x4000;     // turns off the right aligned no wrap rule (DrawText never adds the ellipsis itself)

// The glyph state of fontCacheBeginState_82AD6210 and fontCacheDrawText_82AD6948 (docs/re/ui.md 7.4).
constexpr float kAlphaReference = 8.0f / 255.0f;      // ALPHAFUNC GREATEREQUAL, ALPHAREF 8
constexpr float kTexelStepBias = 1e-5f;               // TexInfo.x: the filter taps sit 2 * x apart, a strike pixel, less a hair
constexpr float kBackgroundMix = 0.01f;               // TexInfo.y: the share of the background texture (none: black)
constexpr float kKernelCentre = 0.1f;                 // g_fontKernel_82BF1A7C: only its centre weight is set

// The font renderer's shadow colours by text colour (keys 0x82BF20CC, shadows 0x82BF20DC; docs/re/ui_style.md 2.4),
// ARGB; any other colour takes the first shadow.
constexpr std::pair<uint32_t, uint32_t> kShadows[] = {{0x00000000u, 0xFF000000u}, {0xFFFFFFFFu, 0xFF000000u}, {0xFF000000u, 0x0F0000FFu}, {0xFF0F0F0Fu, 0x0F0F0F0Fu}};

// The em the metrics are scaled by: the ABC head's ucXuiPointHeight (34 in every font of this build).
float ScaleOf(const fontcache::Face& face, float pointSize) {
  return pointSize * kPointsToPixels / static_cast<float>(std::max<uint8_t>(face.abc().ucXuiPointHeight, 1));
}

// A width in strike pixels at the scale, rounded as the font renderer rounds (floor(v * scale + 0.3)).
float Rounded(float strikePixels, float scale) {
  return static_cast<float>(std::floor(static_cast<double>(strikePixels) * static_cast<double>(scale) + kRoundingBias));
}

// A character as a text draws it: the face that draws it, its ABC record there and the scale of the text's point size
// in that face; no face or record for a character outside the font's range (nothing drawn, nothing measured).
struct TextChar {
  const fontcache::Face* face = nullptr;
  const fontcache::ABCInfo* info = nullptr;
  float scale = 0.0f;
};

TextChar CharOf(char16_t ch, float pointSize) {
  TextChar out;
  out.face = fontcache::fontcacheTextFace(ch);
  out.info = out.face != nullptr ? out.face->Character(ch) : nullptr;
  out.scale = out.face != nullptr ? ScaleOf(*out.face, pointSize) : 0.0f;
  return out;
}

bool IsIcon(char16_t ch) {
  return ch >= kPrivateUseFirst && ch <= kPrivateUseLast;
}

// A character's advance in whole pixels in a plain text (the glyph's advance word XUIFONT kept): its A, B and C widths
// each rounded and summed; nothing for a character the font lacks. An icon is as wide as the font renderer measures
// every private use character, whatever the point size.
int32_t Advance(char16_t ch, float pointSize) {
  if (IsIcon(ch)) {
    return static_cast<int32_t>(kPrivateUseWidth);
  }
  const TextChar c = CharOf(ch, pointSize);
  return c.info != nullptr ? static_cast<int32_t>(Rounded(c.info->cA, c.scale) + Rounded(c.info->cB, c.scale) + Rounded(c.info->cC, c.scale)) : 0;
}

// The line of a text of the point size, in pixels: the meta font's line (the face of its European characters).
int32_t LineHeightOf(float pointSize) {
  const fontcache::Face* face = fontcache::fontcacheTextFace(u'A');
  return face != nullptr ? static_cast<int32_t>(Rounded(static_cast<float>(face->lineHeight()), ScaleOf(*face, pointSize))) : 0;
}

// XUIFONT's line height at the point size (its +52, XUIFONT::Init 826DBA48): the renderer's height less the typeface's
// baseline adjust share of it, which CalculateLineSpacing (826DDB50) rounds up for the line pitch. The game registers its
// font with an adjust of 0.06, so a 37 pixel line steps by 35.
int32_t LineSpacingOf(float pointSize) {
  const float height = static_cast<float>(LineHeightOf(pointSize));
  const float adjust = TypefaceBaselineAdjust() * height;
  return static_cast<int32_t>(std::ceil(height - adjust));
}

// One line of a plain text: its characters (a piece of the text) and their width.
struct TextLine {
  std::u16string_view text;
  int32_t width = 0;
};

// The plain text layout of Xui::XUIFONT (docs/re/ui.md 7): GetLine (826DC2D8) taking the text line by line into a box
// the given width wide.
class PlainTextLines {
 public:
  PlainTextLines(std::u16string_view text, uint32_t style, int32_t width, float pointSize) : text_(text), style_(style), width_(width), pointSize_(pointSize) {}

  // The next line, false when the text is used up. As XUIFONT::DrawText and CountLines did, a line that took nothing
  // (its first character wider than the box) moves on by one character.
  bool Next(TextLine* line) {
    if (done_ || at_ >= text_.size()) {
      return false;
    }
    const size_t start = at_;
    *line = GetLine();
    if (at_ == start) {
      ++at_;
    }
    return true;
  }

 private:
  static bool IsSpace(char16_t ch) { return ch == u' ' || ch == 0x3000; }
  static bool IsLineFeed(char16_t ch) { return ch == u'\r' || ch == u'\n'; }

  char16_t At(size_t index) const { return index < text_.size() ? text_[index] : u'\0'; }

  // Past one carriage return, then one line feed.
  void SkipLineEnd() {
    if (At(at_) == u'\r') {
      ++at_;
    }
    if (At(at_) == u'\n') {
      ++at_;
    }
  }

  // A text that does not wrap: the rest of the line skipped, up to and past its line end.
  void SkipRestOfLine() {
    while (at_ < text_.size() && !IsLineFeed(text_[at_])) {
      ++at_;
    }
    SkipLineEnd();
  }

  TextLine Made(size_t start, size_t end, int32_t width) {
    // White space at the end of a line is not part of it (the single line style keeps it).
    if ((style_ & kStyleSingleLine) == 0) {
      while (end > start + 1 && IsSpace(text_[end - 1])) {
        width -= Advance(text_[--end], pointSize_);
      }
    }
    if ((style_ & kStyleSingleLine) != 0) {
      done_ = true;
    }
    return {text_.substr(start, end - start), width};
  }

  TextLine GetLine() {
    const size_t start = at_;
    // Right aligned without wrapping: the line's start dropped until the rest fits, so its end shows.
    if ((style_ & kStyleRight) != 0 && (style_ & kStyleNoWrap) != 0 && (style_ & kStyleEllipsis) == 0) {
      size_t end = start;
      int32_t width = 0;
      while (end < text_.size() && !IsLineFeed(text_[end])) {
        width += Advance(text_[end++], pointSize_);
      }
      size_t first = start;
      while (width > width_ && first < end) {
        width -= Advance(text_[first++], pointSize_);
      }
      at_ = end;
      SkipLineEnd();
      if ((style_ & kStyleSingleLine) != 0) {
        done_ = true;
      }
      return {text_.substr(first, end - first), width};
    }
    // As many characters as fit, up to a line feed.
    int32_t width = 0;
    char16_t last = 0;
    while (at_ < text_.size() && !IsLineFeed(text_[at_])) {
      const int32_t advance = Advance(text_[at_], pointSize_);
      if (width + advance > width_) {
        break;
      }
      last = text_[at_++];
      width += advance;
    }
    const size_t end = at_;
    if (end >= text_.size()) {
      return Made(start, end, width);
    }
    const char16_t stop = text_[end];
    if (IsLineFeed(stop)) {
      SkipLineEnd();
      return Made(start, end, width);
    }
    // Stopped at a space that may end the line: the spaces and one line end after it go with it.
    if (IsSpace(stop) && (end + 1 >= text_.size() || TextMayBreakBefore(text_[end + 1], stop, style_))) {
      while (IsSpace(At(at_))) {
        ++at_;
      }
      const size_t beforeLineEnd = at_;
      SkipLineEnd();
      if ((style_ & kStyleNoWrap) != 0 && at_ == beforeLineEnd && at_ < text_.size()) {
        SkipRestOfLine();
      }
      return Made(start, end, width);
    }
    // Stopped where the line may break, or anywhere when the text does not wrap.
    if (TextMayBreakBefore(stop, last, style_) || (style_ & kStyleNoWrap) != 0) {
      if ((style_ & kStyleNoWrap) != 0) {
        SkipRestOfLine();
      }
      return Made(start, end, width);
    }
    // Inside a word: back to the last place the line may break, the word going down whole.
    size_t back = end;
    int32_t backWidth = width;
    while (back > start && !TextMayBreakBefore(text_[back], text_[back - 1], style_)) {
      backWidth -= Advance(text_[--back], pointSize_);
    }
    if (back > start) {
      at_ = back;
      while (IsSpace(At(at_))) {
        ++at_;
      }
      SkipLineEnd();
      return Made(start, back, backWidth);
    }
    // A word wider than the box is cut where the box ends.
    return Made(start, end, width);
  }

  std::u16string_view text_;
  uint32_t style_;
  int32_t width_;
  float pointSize_;
  size_t at_ = 0;
  bool done_ = false;
};

// The shadow (outline) colour the font renderer gives a text colour.
uint32_t ShadowOf(uint32_t colour) {
  for (const auto& [key, shadow] : kShadows) {
    if (key == colour) {
      return shadow;
    }
  }
  return kShadows[0].second;
}

// The names no box may cut (uiXuiTextKeepWhole).
std::set<std::u16string, std::less<>>& WholeNames() {
  static std::set<std::u16string, std::less<>> names;
  return names;
}

bool HasWholeName(std::u16string_view text) {
  return std::ranges::any_of(WholeNames(), [text](const std::u16string& name) { return text.find(name) != std::u16string_view::npos; });
}

// Whether a plain text of the style shows all its characters in the box: on one line, or on the lines it wraps to.
bool ShowsWhole(std::u16string_view text, uint32_t style, int32_t boxWidth, int32_t boxHeight, int32_t lineSpacing, float pointSize) {
  if ((style & (kStyleNoWrap | kStyleSingleLine)) != 0) {
    int32_t width = 0;
    for (const char16_t ch : text) {
      width += Advance(ch, pointSize);
    }
    return width <= boxWidth;
  }
  const int32_t pitch = LineSpacingOf(pointSize) + lineSpacing;
  int32_t height = 0;
  PlainTextLines lines(text, style, boxWidth, pointSize);
  for (TextLine line; lines.Next(&line);) {
    height += pitch;
  }
  return height <= std::max(boxHeight, pitch);
}

// The point size a plain text is drawn with: its own, or for one with a name that must be whole the largest that shows it
// all, down to half its own.
float DrawnPointSize(std::u16string_view text, uint32_t style, int32_t boxWidth, int32_t boxHeight, int32_t lineSpacing, float pointSize) {
  if (WholeNames().empty() || !HasWholeName(text)) {
    return pointSize;
  }
  constexpr float kStep = 0.5f;
  const float smallest = pointSize / 2.0f;
  float size = pointSize;
  while (size > smallest && !ShowsWhole(text, style, boxWidth, boxHeight, lineSpacing, size)) {
    size -= kStep;
  }
  return size;
}

// A vertical band of the element's space outside which nothing of a text is drawn (the font renderer clipped each glyph
// quad to its clip rect on the CPU, the texture coordinates with it).
struct Band {
  float top = -1e30f;
  float bottom = 1e30f;
};

// How many screen pixels a canvas unit of the state's element covers: the UI's scale on the display (the canvas fitted
// to it keeping its shape) times the element's own scale.
float ScreenPixelsOf(const DrawState& state) {
  const float width = static_cast<float>(render::renderDevicePixelWidth());
  const float height = static_cast<float>(render::renderDevicePixelHeight());
  const float display = width > 0.0f && height > 0.0f ? std::min(width / kCanvasWidth, height / kCanvasHeight) : 1.0f;
  const ml::mlMtx44& m = state.transform;
  const float element = std::sqrt(std::fabs(m.m[0][0] * m.m[1][1] - m.m[0][1] * m.m[1][0]));
  return display * (element > 0.0f ? element : 1.0f);
}

// The glyph draws of one text: its glyph quads gathered by the atlas page their glyph is in (one draw each; the console
// drew a glyph a draw with the same state, so the order within a text does not matter: glyphs of one text do not overlap
// but by their empty borders), sharing the glyph constants (docs/re/ui.md 7.4).
class GlyphBatch {
 public:
  GlyphBatch(const DrawState& state, uint32_t colour, bool dropShadow) : screenPixels_(ScreenPixelsOf(state)) {
    base_ = MakeDraw(state, UiProgram::kGlyph);
    const DrawTarget& target = CurrentDrawTarget();
    render::ui::UiConstants& c = base_.constants;
    c.vs[0][0] = 2.0f / target.width;  // PosScale: 2 / the target's size
    c.vs[0][1] = 2.0f / target.height;
    ColourToFloat4(colour, c.vs[1]);  // Color
    c.vs[2][0] = 1.0f / kPageSize;    // TexScale: the page's texels, then the background's (the screen, as it has none)
    c.vs[2][1] = 1.0f / kPageSize;
    c.vs[2][2] = 1.0f / target.width;
    c.vs[2][3] = 1.0f / target.height;
    // Transform: the element's 2D affine on the canvas (rows c3, c4, c6), moved to the target's rectangle.
    const ml::mlMtx44& m = state.transform;
    c.vs[3][0] = m.m[0][0];
    c.vs[3][1] = m.m[0][1];
    c.vs[4][0] = m.m[1][0];
    c.vs[4][1] = m.m[1][1];
    c.vs[6][0] = m.m[3][0] - target.left;
    c.vs[6][1] = m.m[3][1] - target.top;
    c.ps[0][0] = 1.0f;  // ChannelSelector: the page's one channel
    c.ps[1][1] = kBackgroundMix;  // TexInfo (x set by the size the glyphs are drawn at)
    c.ps[1][2] = 0.0f;
    c.ps[1][3] = dropShadow ? 1.0f : 0.0f;
    c.ps[3][1] = kKernelCentre;  // Kernel: the centre column's centre row
    ColourToFloat4(ShadowOf(colour), c.ps[5]);  // DropShadow
    c.alpha_test[0] = kAlphaReference;
    c.flags[0] = render::ui::AlphaCompare(render::Compare::kGreaterEqual);
    c.flags[1] = 1;
  }

  // The character's glyph for a cell whose left edge is at cellLeft and whose line's top is at `top` in the element's
  // space, `scale` element units a strike pixel, clipped to the band. Nothing for a character without ink.
  void Add(char16_t ch, float cellLeft, float top, float scale, const Band& band) {
    const TextChar c = CharOf(ch, 0.0f);
    if (c.info == nullptr || IsIcon(ch) || scale <= 0.0f) {
      return;
    }
    const uint32_t line = GlyphAtlas::LineOf(scale * screenPixels_, c.face->lineHeight());
    const fontcache::AtlasGlyph* glyph = fontcache::fontcacheAtlas().Find(*c.face, ch, line);
    if (glyph == nullptr) {
      return;
    }
    // The glyph's origin, as the strike placed the glyph in its cell, and a texel in element units.
    const float texel = scale / glyph->pixels;
    const float originX = cellLeft - static_cast<float>(c.info->cA) * scale;
    const float baseline = top + c.face->baseline() * scale;
    const float x0 = originX + static_cast<float>(glyph->left) * texel;
    const float x1 = x0 + static_cast<float>(glyph->width) * texel;
    float y0 = baseline + static_cast<float>(glyph->top) * texel;
    float y1 = y0 + static_cast<float>(glyph->height) * texel;
    float v0 = static_cast<float>(glyph->y);
    float v1 = v0 + static_cast<float>(glyph->height);
    if (y1 <= band.top || y0 >= band.bottom) {
      return;
    }
    if (y0 < band.top) {
      v0 += (band.top - y0) / texel;
      y0 = band.top;
    }
    if (y1 > band.bottom) {
      v1 -= (y1 - band.bottom) / texel;
      y1 = band.bottom;
    }
    const float u0 = static_cast<float>(glyph->x);
    const float u1 = u0 + static_cast<float>(glyph->width);
    auto [at, added] = draws_.try_emplace(glyph->page.value, base_);
    UiDraw& draw = at->second;
    if (added) {
      const render::Sampling sampling{render::Address::kClampToBorder, render::Address::kClampToBorder, render::Filter::kLinear, render::Filter::kLinear, render::Filter::kPoint};
      draw.textures[0] = {glyph->page, 0, sampling};
      // The outline taps a strike pixel apart, as the console's were a cache texel apart.
      draw.constants.ps[1][0] = 0.5f * glyph->pixels / kPageSize - kTexelStepBias / kPageSize;
    }
    auto corner = [&](float px, float py, float u, float v) {
      UiVertex vertex{};
      vertex.position[0] = px;
      vertex.position[1] = py;
      vertex.uv[0] = u;
      vertex.uv[1] = v;
      vertex.extra[0] = px;  // the background's coordinate: the position (there is no background texture)
      vertex.extra[1] = py;
      draw.vertices.push_back(vertex);
    };
    corner(x0, y0, u0, v0);
    corner(x1, y0, u1, v0);
    corner(x1, y1, u1, v1);
    corner(x0, y0, u0, v0);
    corner(x1, y1, u1, v1);
    corner(x0, y1, u0, v1);
  }

  void Flush() {
    for (auto& [key, draw] : draws_) {
      AddDraw(std::move(draw));
    }
    draws_.clear();
  }

 private:
  float screenPixels_;
  UiDraw base_;
  std::map<uint32_t, UiDraw> draws_;
};

// ---------------------------------------------------------------------------------------------------------------------
// Text icons
// ---------------------------------------------------------------------------------------------------------------------

// A glyph the game registered as an icon (xuiRegisterTextIcon): the callback that gives its texture.
struct TextIcon {
  uiXuiTextIconFunc getTexture = nullptr;
  void* context = nullptr;
};

std::unordered_map<uint32_t, TextIcon>& TextIcons() {
  static std::unordered_map<uint32_t, TextIcon> icons;
  return icons;
}

// What the icon callback is asked with: the height of the font drawing the icon (XuiGetFontHeight's answer).
struct IconQuery {
  uint32_t fontHeight = 0;
};

// The texture of an icon character, through its registered callback (uiTextIconGetTexture). False when the glyph has
// no icon or no texture now.
bool IconTexture(char16_t ch, uint32_t fontHeight, render::TextureRef* out) {
  const auto found = TextIcons().find(ch);
  if (found == TextIcons().end() || found->second.getTexture == nullptr) {
    return false;
  }
  IconQuery query{fontHeight};
  uint16_t width = 0, height = 0, flags = 0;
  void* texture = nullptr;
  float uv[4] = {};
  found->second.getTexture(&query, ch, 0, &width, &height, &flags, &texture, uv);
  if (texture == nullptr) {
    return false;
  }
  *out = *static_cast<const render::TextureRef*>(texture);
  return static_cast<bool>(out->texture);
}

// An icon drawn as its texture over the square at (x, top), clipped to the band, times the text's alpha (the icon
// program's white vertex colour with the character's alpha), placed as XUI placed an image.
void DrawIcon(const DrawState& state, const render::TextureRef& texture, float x, float top, float size, uint32_t colour, const Band& band) {
  float y0 = top, y1 = top + size, v0 = 0.0f, v1 = 1.0f;
  if (y1 <= band.top || y0 >= band.bottom || size <= 0.0f) {
    return;
  }
  if (y0 < band.top) {
    v0 = (band.top - y0) / size;
    y0 = band.top;
  }
  if (y1 > band.bottom) {
    v1 = 1.0f - (y1 - band.bottom) / size;
    y1 = band.bottom;
  }
  UiDraw draw = MakeDraw(state, UiProgram::kPicture);
  draw.textures[0] = {texture.texture, texture.frame, render::kLinearClamp};
  const float alpha = static_cast<float>(colour >> 24) / 255.0f;
  auto corner = [&](float px, float py, float u, float v) {
    UiVertex vertex{};
    vertex.position[0] = px;
    vertex.position[1] = py;
    vertex.uv[0] = u;
    vertex.uv[1] = v;
    vertex.colour[0] = 1.0f;
    vertex.colour[1] = 1.0f;
    vertex.colour[2] = 1.0f;
    vertex.colour[3] = alpha;
    draw.vertices.push_back(vertex);
  };
  const float x1 = x + size;
  corner(x, y0, 0.0f, v0);
  corner(x1, y0, 1.0f, v0);
  corner(x1, y1, 1.0f, v1);
  corner(x, y0, 0.0f, v0);
  corner(x1, y1, 1.0f, v1);
  corner(x, y1, 0.0f, v1);
  AddDraw(std::move(draw));
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Plain texts
// ---------------------------------------------------------------------------------------------------------------------

void DrawText(const Element* element, std::u16string_view text, const DrawState& state) {
  const float ownPointSize = FloatProp(element, u"PointSize", kDefaultPointSize);
  const uint32_t style = WordProp(element, u"TextStyle", 0);
  const int32_t lineSpacing = static_cast<int32_t>(WordProp(element, u"LineSpacingAdjust", 0));
  const int32_t boxWidth = static_cast<int32_t>(element->width);
  const int32_t boxHeight = static_cast<int32_t>(element->height);
  const float pointSize = DrawnPointSize(text, style, boxWidth, boxHeight, lineSpacing, ownPointSize);
  const int32_t fontHeight = LineHeightOf(pointSize);
  const int32_t spacing = LineSpacingOf(pointSize);
  if (text.empty() || fontHeight <= 0) {
    return;
  }
  const uint32_t colour = ModulateColour(WordProp(element, u"TextColor", kDefaultTextColour), state.colourFactor);
  if ((colour >> 24) == 0) {
    return;
  }
  if (platform::input::InputScriptWatching()) {
    platform::input::InputScriptNote(platform::input::RouteSign::kText, ToNarrow(text));  // a test route waiting on a text
  }

  // Xui::XUIFONT::DrawText (826DCBE0) in the element's box: CalculateLineSpacing's line pitch (the font's height and the
  // adjustment, none when that would go below nothing), the lines GetLine gives, vertically centred on the box by their
  // count, each line placed by its alignment; lines are drawn while their top is inside the box and cut at its edges.
  const int32_t pitch = lineSpacing >= -spacing ? spacing + lineSpacing : 0;
  if (boxWidth <= 0 || boxHeight <= 0) {
    return;
  }
  int32_t top = pointSize != ownPointSize ? (LineHeightOf(ownPointSize) - fontHeight) / 2 : 0;  // in the middle of its own line
  if ((style & kStyleVerticalCentre) != 0) {
    int32_t count = 0;
    PlainTextLines counting(text, style, boxWidth, pointSize);
    for (TextLine line; counting.Next(&line);) {
      ++count;
    }
    top = (std::max(lineSpacing, -spacing) - count * pitch + boxHeight) / 2;
  }

  const Band band{0.0f, static_cast<float>(boxHeight)};
  // XUIFONT hands its characters to the font renderer with the box as their clip rect, so an icon is as tall as the box,
  // or 35 when that is above 50, at the pen position on its line (fontDrawChars, 7.6).
  const float iconSize = static_cast<float>(boxHeight) > kIconLargestClip ? kIconFallbackSize : static_cast<float>(boxHeight);
  GlyphBatch batch(state, colour, (style & kStyleDropShadow) != 0);
  PlainTextLines lines(text, style, boxWidth, pointSize);
  int32_t y = top;
  for (TextLine line; y <= boxHeight && lines.Next(&line); y += pitch) {
    int32_t pen = 0;
    if ((style & kStyleCentre) != 0) {
      pen = (boxWidth - line.width) / 2;
    } else if ((style & kStyleRight) != 0) {
      pen = boxWidth - line.width;
    }
    for (const char16_t ch : line.text) {
      if (IsIcon(ch)) {
        render::TextureRef icon;
        if (IconTexture(ch, static_cast<uint32_t>(fontHeight), &icon)) {
          DrawIcon(state, icon, static_cast<float>(pen), static_cast<float>(y), iconSize, colour, band);
        }
        pen += Advance(ch, pointSize);
        continue;
      }
      const TextChar c = CharOf(ch, pointSize);
      if (c.info == nullptr) {
        continue;
      }
      const float a = Rounded(c.info->cA, c.scale);
      batch.Add(ch, static_cast<float>(pen) + a, static_cast<float>(y), c.scale, band);
      pen += Advance(ch, pointSize);
    }
  }
  batch.Flush();
}

// ---------------------------------------------------------------------------------------------------------------------
// The html layout's font
// ---------------------------------------------------------------------------------------------------------------------

float TextLineHeight(float pointSize) {
  return static_cast<float>(LineHeightOf(pointSize));
}

int32_t TextLineSpacing(float pointSize) {
  return LineSpacingOf(pointSize);
}

// fontRendererGetCharMetrics as XuiGetCharMetrics hands it on: the A width (left), the B width and the advance of all
// three, each rounded; a private use character is 38 pixels square.
TextCharMetrics MeasureChar(char16_t ch, float pointSize) {
  if (IsIcon(ch)) {
    return {0.0f, kPrivateUseWidth, kPrivateUseWidth};
  }
  const TextChar c = CharOf(ch, pointSize);
  if (c.info == nullptr) {
    return {};
  }
  return {Rounded(c.info->cA, c.scale), Rounded(c.info->cB, c.scale), Rounded(static_cast<float>(c.info->cA + c.info->cB + c.info->cC), c.scale)};
}

void DrawTextRun(std::u16string_view text, float x, float top, float pointSize, uint32_t colour, bool dropShadow, float clipTop, float clipBottom, const DrawState& state) {
  const float lineHeight = TextLineHeight(pointSize);
  if (text.empty() || lineHeight <= 0.0f || (colour >> 24) == 0) {
    return;
  }
  if (platform::input::InputScriptWatching()) {
    platform::input::InputScriptNote(platform::input::RouteSign::kText, ToNarrow(text));  // a test route waiting on a text
  }
  const Band band{clipTop, clipBottom};
  // The clip rect of a run is its line: an icon is as tall, or 35 when that is above 50.
  const float iconSize = lineHeight > kIconLargestClip ? kIconFallbackSize : lineHeight;
  GlyphBatch batch(state, colour, dropShadow);
  float pen = x;
  for (const char16_t ch : text) {
    const TextCharMetrics metrics = MeasureChar(ch, pointSize);
    render::TextureRef icon;
    if (IsIcon(ch)) {
      if (IconTexture(ch, static_cast<uint32_t>(lineHeight), &icon)) {
        DrawIcon(state, icon, pen, top, iconSize, colour, band);
      }
    } else {
      batch.Add(ch, pen + metrics.left, top, CharOf(ch, pointSize).scale, band);
    }
    pen += std::ceil(metrics.advance);
  }
  batch.Flush();
}

}  // namespace runtime

// Native only: a name no box may cut from now on.
void uiXuiTextKeepWhole(std::u16string_view name) {
  if (!name.empty() && !runtime::WholeNames().contains(name)) {
    runtime::WholeNames().emplace(name);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The text icons' service calls
// ---------------------------------------------------------------------------------------------------------------------

using namespace runtime;

// xuiRegisterTextIcon(glyph, getTexture, context): the glyph is drawn as the texture the callback gives from now on.
int32_t uiXuiRegisterTextIcon(uint32_t glyph, uiXuiTextIconFunc getTexture, void* context) {
  TextIcons()[glyph & 0xFFFFu] = TextIcon{getTexture, context};
  return kXuiOk;
}

// XuiRemoveGlyphSubstitution(glyph): the glyph is a character again.
void uiXuiRemoveGlyphSubstitution(uint32_t glyph) {
  TextIcons().erase(glyph & 0xFFFFu);
}

// XuiGetFontHeight(context, height) (826DFC30): the height of the font an icon is drawn with; the context is the query
// DrawTextRun hands the icon's callback.
void uiXuiGetFontHeight(void* context, uint32_t* height) {
  *height = context != nullptr ? static_cast<const IconQuery*>(context)->fontHeight : 0;
}

// XuiCreateXuiTexture9(device, header, texture) (826E6468): a UI texture over a game texture's frame. Natively the UI
// texture is the frame's reference itself, made once per texture and frame and kept for the program's life, so its
// address stays good while the UI draws it (uiXuiTextureAddRef holds no count).
void uiXuiCreateTexture(render::TextureRef header, void** texture) {
  static std::map<std::pair<uint32_t, uint16_t>, render::TextureRef> textures;
  if (!header.texture) {
    *texture = nullptr;
    return;
  }
  auto [at, added] = textures.try_emplace({header.texture.value, header.frame}, header);
  *texture = &at->second;
}

}  // namespace detip::native::ui
