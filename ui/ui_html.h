#pragma once

// ui, html: XUI's html text (XuiHtml, docs/native_progress_ui_runtime.md, The html control): the html a control
// or element is given read into a tree, laid out into lines of text runs as XUI's CHtmlLayoutRect laid it out, and
// drawn through the font (ui_text.cpp). Private to ui: the html control's messages are HtmlControlMessage
// (ui_runtime.h), its draw is the presenter's in the render walk (ui_drawing.cpp).

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ui/ui_drawing.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui::runtime {

// What a run of html text is drawn with: CHtmlStyleStack's state where the run was laid out. The defaults are the root
// style of CXuiHtmlElementBase::Init: 14 points, black, a white shadow colour, no drop shadow, no alignment.
struct HtmlStyle {
  float pointSize = 14.0f;
  uint32_t colour = 0xFF000000u;        // ARGB, the font tag's color (its alpha always opaque)
  uint32_t shadowColour = 0xFFFFFFFFu;  // the font tag's shadowcolor (kept; the font renderer takes its shadow from its own table)
  bool dropShadow = false;              // inside a <ds>
  uint32_t align = 0;                   // the block alignment bits (kHtmlAlign*)
};

// The alignment bits of a block's align and valign attributes (CHtmlBlockElement::OnTagOpenComplete, the style's +28).
inline constexpr uint32_t kHtmlAlignLeft = 0x1;
inline constexpr uint32_t kHtmlAlignCentre = 0x2;
inline constexpr uint32_t kHtmlAlignRight = 0x4;
inline constexpr uint32_t kHtmlAlignTop = 0x8;
inline constexpr uint32_t kHtmlAlignMiddle = 0x10;
inline constexpr uint32_t kHtmlAlignBottom = 0x20;
inline constexpr uint32_t kHtmlAlignHorizontal = 0x7;
inline constexpr uint32_t kHtmlAlignVertical = 0x38;

// A laid out run of text: its characters on one line and its box in the layout's space (the presenter's, before it is
// scrolled), in whole pixels as XUI laid them out.
struct HtmlRun {
  std::u16string text;
  int32_t x = 0;
  int32_t y = 0;
  int32_t width = 0;
  int32_t height = 0;
  HtmlStyle style;
};

// The html laid out in a box: its runs and the height of all of it (CHtmlElement::LayoutTree's +84).
struct HtmlLayout {
  std::vector<HtmlRun> runs;
  int32_t contentHeight = 0;
};

// The html laid out in a box of that size (CXuiHtmlElementBase::PerformLayout over the tree CHtmlReader reads).
HtmlLayout LayoutHtml(std::u16string_view html, int32_t width, int32_t height);

// XuiHtmlPresenter: its control's html, scrolled, clipped to the presenter (CXuiHtmlElementBase::OnRender).
void DrawHtmlPresenter(const Element* presenter, const DrawState& state);

// XuiHtmlElement: its own Text property's html, laid out in its box.
void DrawHtmlElement(const Element* element, const DrawState& state);

}  // namespace detip::native::ui::runtime
