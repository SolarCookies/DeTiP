// ui, html: XUI's html text, as the console's XuiHtml library (statically linked into the game, 8293C240 to
// 829493C8) did it:
//
// - Reading (CHtmlReader): tags and their attributes, text runs with their white space collapsed and line breaks read as
//   spaces, and the five character references XUI knew (&amp; &lt; &gt; &quot; &nbsp;). A tag's element kind comes from
//   XUI's tag table (XuiHtml::CreateElementForTag, 35 tags): blocks, tables, rows, cells, line breaks, hidden elements
//   and inline containers, which only change the style of what they hold.
// - Styles (CHtmlStyleStack): the font tag's size, color and shadowcolor, the drop shadow of <ds>, the align and valign
//   of blocks; bold, italic and underline choose a font face the game's font renderer does not have, so they draw as
//   plain text, as on the console.
// - Layout (CHtmlLayoutRect, CHtmlLayoutLine): lines filled with text runs, broken at the last place a line may break
//   (XuiHtml::IsValidWordBreakChar over XUI's table of characters that may not begin or end a line), a word too long
//   for its line left to overflow up to its next break; each line as tall as its tallest run and its runs set on its
//   bottom; blocks laid out in a rect of their own and their lines aligned; tables in columns (a cell's width, or the
//   width left shared by the cells without one), rows at least as tall as their height and their cells set at the top,
//   middle or bottom of the row.
// - The control (CXuiHtmlControl): its source text, content size, vertical scrolling in pixels with its targets on
//   whole lines (its LineHeight), moved by its 16 ms timer at its smooth scroll speed.
//
// - The scroll ends (CXuiHtmlControl::UpdateScrollEnds): the visual's ScrollUp and ScrollDown show more above or below,
//   and the one in the scroll's direction shows scrolling while it moves, as speech bubbles' "more" dots do.
//
// Left out, as the game's strings do not use them: images, links, lists, headings and paragraphs' margins, inline style
// attributes, rowspan, the teletype count, the scroll bar's state and the control's own key handling.

#include "ui/ui_html.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <optional>
#include <utility>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "platform/platform_time.h"

namespace detip::native::ui {

namespace runtime {

// XuiHtmlControl's state: the layout of its source text for the presenter's size, and CXuiHtmlControl's scrolling
// fields (its +16 to +124). An XuiHtmlElement keeps only the layout.
struct HtmlState {
  // The html laid out, and the text and box it was laid out for.
  std::u16string source;
  int32_t width = -1;
  int32_t height = -1;
  HtmlLayout layout;

  uint32_t scrolling = 0;      // +16: 2 down, 1 up, 0 still
  int32_t position = 0;        // +20: the pixels scrolled from the top
  int32_t target = 0;          // +24: where the scroll stops
  int32_t maxPosition = 0;     // +28: the content's height less the presenter's, 0 or more
  int32_t direction = 0;       // +32
  int32_t upState = 0;         // +36: the ScrollUp end's state (0 nothing above, 1 more above, 2 scrolling up)
  int32_t downState = 0;       // +40: the ScrollDown end's state (0 nothing below, 1 more below, 2 scrolling down)
  std::u16string endsSource;   // the text the scroll ends were last set for (OnSetSourceText sets them with force)
  platform::Ticks lastTick = 0;  // +104: the timer's last run
  float exactPosition = 0.0f;  // +108
  float velocity = 0.0f;       // +112: pixels a second, signed
  float speed = 3.0f;          // +116: lines a second as a scroll starts
  float acceleration = 0.02f;  // +120: the speed's growth each timer run
  float maxSpeed = 20.0f;      // +124: lines a second at most
};

namespace {

// CXuiHtmlControl's messages beside those ui_runtime.h names.
constexpr uint32_t kXmGetSmoothScroll = 2034;  // data: uiXuiSmoothScroll_s
constexpr uint32_t kXmSetSmoothScroll = 2035;  // data: uiXuiSmoothScroll_s
constexpr uint32_t kXmGetContentDims = 2046;   // data: uiXuiContentDims_s
constexpr uint32_t kXmVScroll = 2047;          // data: {the position}

constexpr uint32_t kScrollTimer = 0;           // the control's timer id (CXuiHtmlControl::StartScrollingTimer)
constexpr uint32_t kScrollTimerMs = 16;
constexpr float kLongestTimerStep = 33.333332f;  // OnTimer: a run moves the scroll by at most this many milliseconds
constexpr int32_t kDefaultLineHeight = 28;     // CXuiHtmlControl::GetDefaultLineHeight
constexpr uint32_t kScrollingDown = 2;
constexpr uint32_t kScrollingUp = 1;

// ---------------------------------------------------------------------------------------------------------------------
// Reading (CHtmlReader)
// ---------------------------------------------------------------------------------------------------------------------

// What an element of the tree is to the layout (its CHtmlElement flags: 1 block, 2 text run, 4 container, 8 hidden,
// 0x10 a new line after it).
enum class NodeKind : uint8_t {
  kContainer,  // an inline element: its style for what it holds (font, ds, b, a, span, body, unknown tags)
  kText,       // a text run
  kBreak,      // br
  kBlock,      // div, p, h1 to h6, li, ul, ol
  kTable,      // table
  kRow,        // tr
  kCell,       // td
  kHidden,     // script, style, head (and img, which the game's strings do not use)
};

struct HtmlNode {
  NodeKind kind = NodeKind::kContainer;
  std::u16string tag;  // lower case
  std::vector<std::pair<std::u16string, std::u16string>> attributes;  // names lower case
  std::u16string text;  // a text run's characters
  std::vector<HtmlNode> children;

  const std::u16string* Attribute(std::u16string_view name) const {
    for (const auto& [key, value] : attributes) {
      if (key == name) {
        return &value;
      }
    }
    return nullptr;
  }
};

char16_t Lower(char16_t ch) {
  return ch >= u'A' && ch <= u'Z' ? static_cast<char16_t>(ch - u'A' + u'a') : ch;
}

std::u16string LowerCase(std::u16string_view text) {
  std::u16string out(text);
  for (char16_t& ch : out) {
    ch = Lower(ch);
  }
  return out;
}

bool IsSpace(char16_t ch) {
  return ch == u' ' || ch == u'\t' || ch == u'\r' || ch == u'\n';
}

// XUI's tag table (0x82049A90), by the kind of element each makes.
NodeKind KindOf(std::u16string_view tag) {
  static constexpr std::pair<std::u16string_view, NodeKind> kTags[] = {
      {u"br", NodeKind::kBreak},   {u"div", NodeKind::kBlock},    {u"p", NodeKind::kBlock},      {u"h1", NodeKind::kBlock},
      {u"h2", NodeKind::kBlock},   {u"h3", NodeKind::kBlock},     {u"h4", NodeKind::kBlock},     {u"h5", NodeKind::kBlock},
      {u"h6", NodeKind::kBlock},   {u"li", NodeKind::kBlock},     {u"ul", NodeKind::kBlock},     {u"ol", NodeKind::kBlock},
      {u"table", NodeKind::kTable}, {u"tr", NodeKind::kRow},      {u"td", NodeKind::kCell},      {u"script", NodeKind::kHidden},
      {u"style", NodeKind::kHidden}, {u"head", NodeKind::kHidden}, {u"img", NodeKind::kHidden},
  };
  for (const auto& [name, kind] : kTags) {
    if (name == tag) {
      return kind;
    }
  }
  return NodeKind::kContainer;
}

// Elements that hold nothing, whether or not their tag closes itself.
bool IsVoid(NodeKind kind, std::u16string_view tag) {
  return kind == NodeKind::kBreak || tag == u"img";
}

class HtmlReader {
 public:
  explicit HtmlReader(std::u16string_view html) : html_(html) {}

  // CHtmlReader::Read: the root (a container) and everything under it. Tags left open close at the end.
  HtmlNode Read() {
    HtmlNode root;
    open_.push_back(&root);
    while (at_ < html_.size()) {
      if (html_[at_] == u'<') {
        ReadTag();
      } else {
        ReadTextRun();
      }
    }
    return root;
  }

 private:
  // GetNextChar: a character reference resolved, a line break (CR LF or LF, and a lone CR) read as a space.
  char16_t NextChar() {
    const char16_t ch = html_[at_];
    if (ch == u'&') {
      static constexpr std::pair<std::u16string_view, char16_t> kReferences[] = {{u"amp;", u'&'}, {u"lt;", u'<'}, {u"gt;", u'>'}, {u"quot;", u'"'}, {u"nbsp;", 0x00A0}};
      for (const auto& [name, value] : kReferences) {
        if (html_.size() - at_ - 1 >= name.size() && LowerCase(html_.substr(at_ + 1, name.size())) == name) {
          at_ += name.size() + 1;
          return value;
        }
      }
    }
    ++at_;
    if (ch == u'\r') {
      if (at_ < html_.size() && html_[at_] == u'\n') {
        ++at_;
      }
      return u' ';
    }
    return ch == u'\n' ? u' ' : ch;
  }

  // ReadTextRun: the characters up to the next tag, a white space after another dropped (the last one read is
  // remembered across tags).
  void ReadTextRun() {
    std::u16string text;
    while (at_ < html_.size() && html_[at_] != u'<') {
      const char16_t ch = NextChar();
      const bool space = IsSpace(ch);
      if (!lastWasSpace_ || !space) {
        text.push_back(ch);
      }
      lastWasSpace_ = space;
    }
    if (!text.empty()) {
      HtmlNode node;
      node.kind = NodeKind::kText;
      node.text = std::move(text);
      open_.back()->children.push_back(std::move(node));
    }
  }

  void SkipSpace() {
    while (at_ < html_.size() && IsSpace(html_[at_])) {
      ++at_;
    }
  }

  // Skips past the end marker; to the end of the html when it is missing.
  void SkipPast(std::u16string_view end) {
    const size_t found = html_.find(end, at_);
    at_ = found == std::u16string_view::npos ? html_.size() : found + end.size();
  }

  std::u16string ReadName() {
    const size_t start = at_;
    while (at_ < html_.size() && !IsSpace(html_[at_]) && html_[at_] != u'>' && html_[at_] != u'/' && html_[at_] != u'=') {
      ++at_;
    }
    return LowerCase(html_.substr(start, at_ - start));
  }

  // ReadAttribute: a name, then a value in double or single quotes or up to the next white space or the tag's end.
  std::u16string ReadValue() {
    if (at_ < html_.size() && (html_[at_] == u'"' || html_[at_] == u'\'')) {
      const char16_t quote = html_[at_++];
      const size_t start = at_;
      while (at_ < html_.size() && html_[at_] != quote) {
        ++at_;
      }
      std::u16string value(html_.substr(start, at_ - start));
      if (at_ < html_.size()) {
        ++at_;
      }
      return value;
    }
    const size_t start = at_;
    while (at_ < html_.size() && !IsSpace(html_[at_]) && html_[at_] != u'>') {
      ++at_;
    }
    return std::u16string(html_.substr(start, at_ - start));
  }

  // ReadTag: a comment or processing instruction skipped; a closing tag closes the innermost open element of its name
  // and everything opened inside it (one of no open element is ignored); an opening tag adds its element to the open
  // one and opens it, unless it holds nothing.
  void ReadTag() {
    const std::u16string_view rest = html_.substr(at_);
    if (rest.starts_with(u"<!--")) {
      SkipPast(u"-->");
      return;
    }
    if (rest.starts_with(u"<?") || rest.starts_with(u"<!")) {
      SkipPast(u">");
      return;
    }
    ++at_;
    const bool closing = at_ < html_.size() && html_[at_] == u'/';
    if (closing) {
      ++at_;
    }
    const std::u16string tag = ReadName();
    if (closing) {
      SkipPast(u">");
      for (size_t index = open_.size(); index-- > 1;) {
        if (open_[index]->tag == tag) {
          open_.resize(index);
          break;
        }
      }
      return;
    }
    HtmlNode node;
    node.tag = tag;
    node.kind = KindOf(tag);
    bool selfClosed = false;
    while (at_ < html_.size()) {
      SkipSpace();
      if (at_ >= html_.size()) {
        break;
      }
      if (html_[at_] == u'>') {
        ++at_;
        break;
      }
      if (html_[at_] == u'/') {
        selfClosed = true;
        ++at_;
        continue;
      }
      std::u16string name = ReadName();
      SkipSpace();
      std::u16string value;
      if (at_ < html_.size() && html_[at_] == u'=') {
        ++at_;
        SkipSpace();
        value = ReadValue();
      }
      if (name.empty()) {
        ++at_;  // a stray character
        continue;
      }
      node.attributes.emplace_back(std::move(name), std::move(value));
    }
    if (tag.empty()) {
      return;
    }
    HtmlNode* parent = open_.back();
    parent->children.push_back(std::move(node));
    if (!selfClosed && !IsVoid(parent->children.back().kind, tag)) {
      open_.push_back(&parent->children.back());
    }
  }

  std::u16string_view html_;
  size_t at_ = 0;
  bool lastWasSpace_ = false;
  std::vector<HtmlNode*> open_;  // the element being read into and its open ancestors; each lives in its parent's
                                 // children, which only grow at the innermost open element
};

// ---------------------------------------------------------------------------------------------------------------------
// Styles (CHtmlStyleStack)
// ---------------------------------------------------------------------------------------------------------------------

// A whole number at the start of the text (wtol, wcstoul), 0 for none.
int32_t Number(std::u16string_view text) {
  size_t at = 0;
  while (at < text.size() && IsSpace(text[at])) {
    ++at;
  }
  bool negative = false;
  if (at < text.size() && (text[at] == u'-' || text[at] == u'+')) {
    negative = text[at] == u'-';
    ++at;
  }
  int64_t value = 0;
  while (at < text.size() && text[at] >= u'0' && text[at] <= u'9' && value < 0x7FFFFFFF) {
    value = value * 10 + (text[at] - u'0');
    ++at;
  }
  return static_cast<int32_t>(negative ? -value : value);
}

// CHtmlAttribute::GetColorValue: "#%x"; false when it does not read.
bool Colour(std::u16string_view text, uint32_t* out) {
  if (text.empty() || text.front() != u'#') {
    return false;
  }
  uint32_t value = 0;
  size_t at = 1;
  for (; at < text.size(); ++at) {
    const char16_t ch = Lower(text[at]);
    const uint32_t digit = ch >= u'0' && ch <= u'9' ? ch - u'0' : ch >= u'a' && ch <= u'f' ? ch - u'a' + 10 : 16;
    if (digit == 16) {
      break;
    }
    value = (value << 4) | digit;
  }
  if (at == 1) {
    return false;
  }
  *out = value;
  return true;
}

// CHtmlDimension::Parse: a width or height in pixels, or a percentage of the room there is.
struct Dimension {
  enum class Unit : uint8_t { kNone, kPixels, kPercent };
  Unit unit = Unit::kNone;
  int32_t value = 0;

  static Dimension Of(const HtmlNode& node, std::u16string_view name) {
    const std::u16string* text = node.Attribute(name);
    if (text == nullptr || text->empty()) {
      return {};
    }
    size_t end = 0;
    while (end < text->size() && (*text)[end] >= u'0' && (*text)[end] <= u'9') {
      ++end;
    }
    const bool percent = end < text->size() && (*text)[end] == u'%';
    return {percent ? Unit::kPercent : Unit::kPixels, std::max(0, Number(*text))};
  }

  bool Set() const { return unit != Unit::kNone; }

  // In pixels, a percentage of `room`; `room` when not set.
  int32_t Resolve(int32_t room) const {
    switch (unit) {
      case Unit::kPixels: return value;
      case Unit::kPercent: return value * room / 100;
      default: return room;
    }
  }
};

bool IsBlockKind(NodeKind kind) {
  return kind == NodeKind::kBlock || kind == NodeKind::kTable || kind == NodeKind::kRow || kind == NodeKind::kCell;
}

// The style inside an element, from the style outside it: what the element's InitResources pushed.
HtmlStyle StyleInside(const HtmlNode& node, const HtmlStyle& outside) {
  HtmlStyle style = outside;
  if (node.tag == u"font") {
    // CHtmlFontElement::InitResources: a size (a percentage of the size outside), 0 for the size outside; the colour
    // always opaque; the shadow colour as given.
    if (const std::u16string* size = node.Attribute(u"size")) {
      int32_t points = Number(*size);
      if (size->find(u'%') != std::u16string::npos) {
        points = static_cast<int32_t>(static_cast<float>(points) * 0.01f * outside.pointSize);
      }
      style.pointSize = points != 0 ? static_cast<float>(points) : outside.pointSize;
    }
    uint32_t colour = 0;
    if (const std::u16string* text = node.Attribute(u"color"); text != nullptr && Colour(*text, &colour)) {
      style.colour = colour | 0xFF000000u;
    }
    if (const std::u16string* text = node.Attribute(u"shadowcolor"); text != nullptr && Colour(*text, &colour)) {
      style.shadowColour = colour;
    }
  } else if (node.tag == u"ds") {
    style.dropShadow = true;  // CHtmlDSElement: the style's 0x80
  } else if (IsBlockKind(node.kind)) {
    // CHtmlBlockElement::OnTagOpenComplete: align and valign replace the alignment outside, each on its own axis.
    uint32_t align = 0;
    if (const std::u16string* text = node.Attribute(u"align")) {
      const std::u16string value = LowerCase(*text);
      align |= value == u"left" ? kHtmlAlignLeft : value == u"center" ? kHtmlAlignCentre : value == u"right" ? kHtmlAlignRight : 0u;
    }
    if (const std::u16string* text = node.Attribute(u"valign")) {
      const std::u16string value = LowerCase(*text);
      align |= value == u"top" ? kHtmlAlignTop : value == u"middle" ? kHtmlAlignMiddle : value == u"bottom" ? kHtmlAlignBottom : 0u;
    }
    if ((align & kHtmlAlignHorizontal) != 0) {
      style.align = (style.align & ~kHtmlAlignHorizontal) | (align & kHtmlAlignHorizontal);
    }
    if ((align & kHtmlAlignVertical) != 0) {
      style.align = (style.align & ~kHtmlAlignVertical) | (align & kHtmlAlignVertical);
    }
  }
  return style;
}

// ---------------------------------------------------------------------------------------------------------------------
// Line breaks (XuiHtml::IsValidWordBreakChar, Xui::GetBreakInfo)
// ---------------------------------------------------------------------------------------------------------------------

// XUI's characters that may not begin a line (closing punctuation) or end one (opening punctuation), 0x82BF9040.
struct BreakInfo {
  char16_t ch;
  bool noBegin;
  bool noEnd;
};
constexpr BreakInfo kBreakInfo[] = {
    {0x0020, 1, 0}, {0x0021, 1, 0}, {0x0022, 1, 1}, {0x0024, 0, 1}, {0x0025, 1, 0}, {0x0027, 1, 1}, {0x0028, 0, 1}, {0x0029, 1, 0}, {0x002C, 1, 0}, {0x002E, 1, 1},
    {0x002F, 1, 1}, {0x003A, 1, 0}, {0x003B, 1, 0}, {0x003F, 1, 0}, {0x005B, 0, 1}, {0x005C, 0, 1}, {0x005D, 1, 0}, {0x007B, 0, 1}, {0x007D, 1, 0}, {0x00A2, 1, 0},
    {0x00A3, 0, 1}, {0x00A5, 0, 1}, {0x00A7, 0, 1}, {0x00A8, 1, 0}, {0x00A9, 1, 0}, {0x00AE, 1, 0}, {0x00B0, 1, 0}, {0x00B7, 1, 1}, {0x02C7, 1, 0}, {0x02C9, 1, 0},
    {0x2013, 1, 0}, {0x2014, 1, 0}, {0x2015, 1, 0}, {0x2016, 1, 0}, {0x2018, 0, 1}, {0x2019, 1, 1}, {0x201C, 0, 1}, {0x201D, 1, 0}, {0x2022, 1, 0}, {0x2025, 1, 0},
    {0x2026, 1, 0}, {0x2027, 1, 0}, {0x2032, 1, 0}, {0x2033, 1, 0}, {0x2035, 0, 1}, {0x2103, 1, 0}, {0x2236, 1, 0}, {0x2122, 1, 0}, {0x2574, 1, 0}, {0x266F, 0, 1},
    {0x3001, 1, 0}, {0x3002, 1, 0}, {0x3003, 1, 0}, {0x3005, 1, 0}, {0x3008, 0, 1}, {0x3009, 1, 0}, {0x300A, 0, 1}, {0x300B, 1, 0}, {0x300C, 0, 1}, {0x300D, 1, 0},
    {0x300E, 0, 1}, {0x300F, 1, 0}, {0x3010, 0, 1}, {0x3011, 1, 0}, {0x3012, 0, 1}, {0x3014, 0, 1}, {0x3015, 1, 0}, {0x3016, 0, 1}, {0x3017, 1, 0}, {0x301D, 0, 1},
    {0x301E, 1, 0}, {0x301F, 1, 0}, {0x3041, 1, 0}, {0x3043, 1, 0}, {0x3045, 1, 0}, {0x3047, 1, 0}, {0x3049, 1, 0}, {0x3063, 1, 0}, {0x3083, 1, 0}, {0x3085, 1, 0},
    {0x3087, 1, 0}, {0x308E, 1, 0}, {0x3099, 1, 0}, {0x309A, 1, 0}, {0x309B, 1, 0}, {0x309C, 1, 0}, {0x309D, 1, 0}, {0x309E, 1, 0}, {0x30A1, 1, 0}, {0x30A3, 1, 0},
    {0x30A5, 1, 0}, {0x30A7, 1, 0}, {0x30A9, 1, 0}, {0x30C3, 1, 0}, {0x30E3, 1, 0}, {0x30E5, 1, 0}, {0x30E7, 1, 0}, {0x30EE, 1, 0}, {0x30F5, 1, 0}, {0x30F6, 1, 0},
    {0x30FB, 1, 0}, {0x30FC, 1, 0}, {0x30FD, 1, 0}, {0x30FE, 1, 0}, {0xFE30, 1, 0}, {0xFE50, 1, 0}, {0xFE51, 1, 0}, {0xFE52, 1, 0}, {0xFE54, 1, 0}, {0xFE55, 1, 0},
    {0xFE56, 1, 0}, {0xFE57, 1, 0}, {0xFE59, 0, 1}, {0xFE5A, 1, 0}, {0xFE5B, 0, 1}, {0xFE5C, 1, 0}, {0xFE5D, 0, 1}, {0xFE5E, 1, 0}, {0xFF01, 1, 0}, {0xFF02, 1, 0},
    {0xFF04, 0, 1}, {0xFF05, 1, 0}, {0xFF07, 1, 0}, {0xFF08, 0, 1}, {0xFF09, 1, 0}, {0xFF0C, 1, 0}, {0xFF0E, 1, 0}, {0xFF1A, 1, 0}, {0xFF1B, 1, 0}, {0xFF1F, 1, 0},
    {0xFF20, 0, 1}, {0xFF3B, 0, 1}, {0xFF3D, 1, 0}, {0xFF40, 1, 0}, {0xFF5B, 0, 1}, {0xFF5C, 1, 0}, {0xFF5D, 1, 0}, {0xFF5E, 1, 0}, {0xFF61, 1, 0}, {0xFF64, 1, 0},
    {0xFF70, 1, 0}, {0xFF9E, 1, 0}, {0xFF9F, 1, 0}, {0xFFE0, 1, 1}, {0xFFE1, 0, 1}, {0xFFE5, 0, 1}, {0xFFE6, 0, 1},
};

BreakInfo BreakInfoOf(char16_t ch) {
  const auto found = std::lower_bound(std::begin(kBreakInfo), std::end(kBreakInfo), ch, [](const BreakInfo& info, char16_t key) { return info.ch < key; });
  return found != std::end(kBreakInfo) && found->ch == ch ? *found : BreakInfo{ch, false, false};
}

// Whether a line may break before `ch`, the character before it `previous`: after a space (or a character of the
// scripts that break anywhere, the private use icons among them) unless `ch` may not begin a line; after a character
// that may end a line only if `ch` may begin one; never after one that may not end a line.
bool MayBreakBefore(char16_t ch, char16_t previous) {
  if (ch == u' ' && previous == u' ') {
    return true;
  }
  const BreakInfo before = BreakInfoOf(previous);
  if (before.noEnd) {
    return false;
  }
  const BreakInfo at = BreakInfoOf(ch);
  if (previous == u' ' || (previous >= 0x3040 && previous < 0xF000) || previous >= 0xFF66) {
    return !at.noBegin;
  }
  return before.noBegin && !at.noBegin;
}

// ---------------------------------------------------------------------------------------------------------------------
// Layout (CHtmlLayoutRect, CHtmlLayoutLine)
// ---------------------------------------------------------------------------------------------------------------------

// A laid out element: a piece of a text run, a line break, or a block, table, row or cell with what it holds. In whole
// pixels relative to the box holding it, as XUI kept each element's rect relative to its parent's.
struct Box {
  enum class Kind : uint8_t { kText, kBreak, kBlock };
  Kind kind = Kind::kBlock;
  int32_t x = 0;
  int32_t y = 0;
  int32_t width = 0;
  int32_t height = 0;
  const HtmlNode* node = nullptr;  // a text piece's run
  size_t begin = 0;                // a text piece's characters of its run
  size_t end = 0;
  HtmlStyle style;                 // a text piece's or break's
  std::vector<Box> children;       // a block's, table's, row's or cell's
};

int32_t Advance(char16_t ch, float pointSize) {
  return static_cast<int32_t>(std::ceil(MeasureChar(ch, pointSize).advance));
}

// A text run's height (CHtmlTextRunElement::Measure through XuiMeasureText): XUIFONT's line pitch at its size.
int32_t LineHeightOf(const HtmlStyle& style) {
  return TextLineSpacing(style.pointSize);
}

// A table's columns (CHtmlTableElement::OnTagClose): the width each asks for, and the width left for those that do
// not, shared by them.
struct Columns {
  std::vector<Dimension> widths;
  int32_t autoCount = 0;
  int32_t autoWidth = 0;

  int32_t Width(size_t column, int32_t tableWidth) const {
    const Dimension& width = widths[column];
    if (width.Set()) {
      return width.Resolve(tableWidth);
    }
    return autoCount > 0 ? autoWidth / autoCount : 0;
  }
};

// The cells of a row (its td children) and the rows of a table (its tr children).
std::vector<const HtmlNode*> ChildrenOfKind(const HtmlNode& node, NodeKind kind) {
  std::vector<const HtmlNode*> out;
  for (const HtmlNode& child : node.children) {
    if (child.kind == kind) {
      out.push_back(&child);
    }
  }
  return out;
}

// A rect laid out line by line (CHtmlLayoutRect): what is added goes into its owner box, text and line breaks on the
// lines, blocks and tables between them.
class LayoutRect {
 public:
  LayoutRect(Box* owner, int32_t width, int32_t height, std::vector<HtmlStyle> styles) : owner_(owner), width_(width), height_(height), styles_(std::move(styles)) {
    CreateNewLine();
  }

  // CHtmlLayoutRect::Add.
  void Add(const HtmlNode& node) {
    switch (node.kind) {
      case NodeKind::kHidden:
        return;
      case NodeKind::kTable:
        AddTable(node);
        return;
      case NodeKind::kBlock:
      case NodeKind::kRow:
      case NodeKind::kCell:
        AddBlock(node);
        return;
      case NodeKind::kText:
        AddTextRun(node, 0, node.text.size(), styles_.back());
        return;
      case NodeKind::kBreak:
        AddBreak(styles_.back());
        return;
      case NodeKind::kContainer:
        styles_.push_back(StyleInside(node, styles_.back()));
        for (const HtmlNode& child : node.children) {
          Add(child);
        }
        styles_.pop_back();
        return;
    }
  }

  // CHtmlLayoutRect::LayoutBlockElement: the block's children inside its style, its lines aligned.
  void LayoutBlock(const HtmlNode& node) {
    styles_.push_back(StyleInside(node, styles_.back()));
    for (const HtmlNode& child : node.children) {
      Add(child);
    }
    Done(styles_.back().align);
    styles_.pop_back();
  }

  // CHtmlLayoutRect::Done: the last line ended, every line moved by the horizontal alignment. The height laid out.
  int32_t Done(uint32_t align) {
    Line& line = lines_.back();
    AdjustHeights(line, y_);
    y_ += line.extent;
    if ((align & (kHtmlAlignCentre | kHtmlAlignRight)) != 0) {
      for (const Line& each : lines_) {
        const int32_t shift = (align & kHtmlAlignCentre) != 0 ? (width_ - each.x) / 2 : width_ - each.x;
        for (const size_t item : each.items) {
          owner_->children[item].x += shift;
        }
      }
    }
    return y_;
  }

  int32_t Height() const { return y_; }

 private:
  // CHtmlLayoutLine: its pen, its width, its tallest item, the items on it and the last place it may break.
  struct Line {
    int32_t x = 0;
    int32_t width = 0;
    int32_t height = 0;
    int32_t extent = 0;             // the line's height once its items are set (AdjustHeights, +20)
    std::vector<size_t> items;      // the owner's children on the line, in order
    bool canBreak = false;          // +60: where it may break
    size_t breakItem = 0;           // the item (its index on the line) the break is in, or after
    std::optional<size_t> breakAt;  // +64: the character of that text piece the next line would start with; none for
                                    // a break after a line break or other element
    int32_t breakWidth = 0;         // +68: the line's width up to the break
    char16_t previous = 0;          // +72: the last character added
  };

  Line& Current() { return lines_.back(); }

  // CHtmlLayoutRect::CreateNewLine.
  void CreateNewLine() {
    Line line;
    line.width = width_;
    lines_.push_back(std::move(line));
  }

  // CHtmlLayoutRect::NewLine: the current line ended (when it holds anything) and a new one begun.
  void NewLine() {
    Line& line = Current();
    if (line.items.empty()) {
      return;
    }
    AdjustHeights(line, y_);
    y_ += line.extent;
    CreateNewLine();
  }

  // CHtmlLayoutLine::AdjustHeights: each item set on the bottom of the line (every run's baseline offset is 0), the
  // line's height taken, then the items moved down to the line's place in the rect.
  void AdjustHeights(Line& line, int32_t offset) {
    line.extent = 0;
    for (const size_t index : line.items) {
      Box& box = owner_->children[index];
      if (box.height != line.height) {
        box.y = box.y - box.height + line.height;
      }
      line.extent = std::max(line.extent, box.y + box.height);
      box.y += offset;
    }
  }

  // CHtmlLayoutLine::AddToList: the item set at the pen and the pen moved past it; after anything but text the line
  // may break.
  void AddToList(Box&& box) {
    Line& line = Current();
    if (box.kind != Box::Kind::kText) {
      line.canBreak = true;
      line.breakItem = line.items.size();
      line.breakAt.reset();
      line.breakWidth = 0;
      line.previous = 0;
    }
    box.x = line.x;
    box.y = 0;
    line.height = std::max(line.height, box.height);
    line.x += box.width;
    owner_->children.push_back(std::move(box));
    line.items.push_back(owner_->children.size() - 1);
  }

  // A br (CHtmlBrElement): as tall as its font's line, then a new line.
  void AddBreak(const HtmlStyle& style) {
    Box box;
    box.kind = Box::Kind::kBreak;
    box.height = LineHeightOf(style);
    box.style = style;
    AddToList(std::move(box));
    NewLine();
  }

  Box TextPiece(const HtmlNode& node, size_t begin, size_t end, int32_t width, const HtmlStyle& style) const {
    Box box;
    box.kind = Box::Kind::kText;
    box.node = &node;
    box.begin = begin;
    box.end = end;
    box.width = width;
    box.height = LineHeightOf(style);
    box.style = style;
    return box;
  }

  // CHtmlLayoutLine::AddTextRun: the run's characters [begin, end) on the line, its white space at the start of a line
  // dropped; where a character does not fit, the line breaks at its last break (the run itself added first), and a
  // word with no break before it runs on to its next break first.
  void AddTextRun(const HtmlNode& node, size_t begin, size_t end, const HtmlStyle& style) {
    const std::u16string& text = node.text;
    Line& line = Current();
    size_t start = begin;
    if (line.items.empty()) {
      while (start < end && IsSpace(text[start])) {
        ++start;
      }
    }
    if (start == end) {
      return;
    }
    const size_t item = line.items.size();  // the index the run gets on the line
    const auto breakHere = [&](size_t at, int32_t pen) {
      line.canBreak = true;
      line.breakItem = item;
      line.breakAt = at;
      line.breakWidth = pen - line.x;
    };
    int32_t pen = line.x;
    for (size_t at = start; at < end; ++at) {
      const char16_t ch = text[at];
      const TextCharMetrics metrics = MeasureChar(ch, style.pointSize);
      const int32_t advance = static_cast<int32_t>(std::ceil(metrics.advance));
      if (MayBreakBefore(ch, line.previous)) {
        breakHere(at, pen);
      }
      const int32_t needed = std::max(advance, static_cast<int32_t>(metrics.width + 0.5f));
      if (needed + pen <= line.width) {
        pen += advance;
      } else if (!IsSpace(ch)) {
        if (!line.canBreak) {
          for (size_t next = at; next < end; ++next) {
            pen += Advance(text[next], style.pointSize);
            if (MayBreakBefore(text[next], line.previous)) {
              breakHere(next, pen);
              break;
            }
            line.previous = text[next];
          }
        }
        int32_t width = 0;
        for (size_t each = start; each < end; ++each) {
          width += Advance(text[each], style.pointSize);
        }
        AddToList(TextPiece(node, start, end, width, style));
        BreakLine(ch);
        return;
      }
      line.previous = ch;
    }
    AddToList(TextPiece(node, start, end, pen - line.x, style));
  }

  // CHtmlLayoutLine::BreakLine: the line broken where it last may: a text piece split there (its first part as wide as
  // the line up to the break), the rest of the line moved to a new one; after an element, what follows it moves (the
  // element too when the character that did not fit may not begin a line). Without a break the line ends overfull.
  void BreakLine(char16_t ch) {
    Line& line = Current();
    if (!line.canBreak) {
      NewLine();
      return;
    }
    std::optional<Box> rest;
    size_t from = line.breakItem;
    if (line.breakAt.has_value()) {
      Box& piece = owner_->children[line.items[line.breakItem]];
      Box tail = piece;
      tail.begin = *line.breakAt;
      piece.end = *line.breakAt;
      piece.width = line.breakWidth;
      rest = std::move(tail);
      ++from;
    } else if (!BreakInfoOf(ch).noBegin) {
      ++from;
    }
    MoveToNewLine(from, std::move(rest));
  }

  // CHtmlLayoutLine::MoveNodesToNewLine: the line's items from `from` on taken off it (nothing when that is its first),
  // its height and pen worked out again from what is left, a new line begun and the split off rest and the items
  // added to it again.
  void MoveToNewLine(size_t from, std::optional<Box> rest) {
    Line& line = Current();
    if (from == 0 && !line.items.empty()) {
      return;
    }
    std::vector<Box> moved;
    if (from < line.items.size()) {
      const size_t first = line.items[from];
      moved.assign(std::make_move_iterator(owner_->children.begin() + static_cast<std::ptrdiff_t>(first)), std::make_move_iterator(owner_->children.end()));
      owner_->children.resize(first);
      line.items.resize(from);
    }
    line.height = 0;
    for (const size_t index : line.items) {
      const Box& box = owner_->children[index];
      line.height = std::max(line.height, box.height);
      line.x = box.x + box.width;
    }
    NewLine();
    if (rest.has_value()) {
      AddAgain(*rest);
    }
    for (const Box& box : moved) {
      AddAgain(box);
    }
  }

  void AddAgain(const Box& box) {
    if (box.kind == Box::Kind::kText) {
      AddTextRun(*box.node, box.begin, box.end, box.style);
    } else if (box.kind == Box::Kind::kBreak) {
      AddBreak(box.style);
    }
  }

  // CHtmlLayoutRect::AddBlockElement: a new line, the block laid out in a rect of its own as wide as this one and as
  // tall as what is left of it, placed below the lines so far.
  void AddBlock(const HtmlNode& node) {
    NewLine();
    Box block;
    LayoutRect inner(&block, width_, height_ - y_, styles_);
    inner.LayoutBlock(node);
    block.y = y_;
    block.width = width_;
    block.height = inner.Height();
    y_ += block.height;
    owner_->children.push_back(std::move(block));
    CreateNewLine();
  }

  // CHtmlLayoutRect::AddTable: a new line, the table as wide and tall as it asks (of this rect's whole size) or as
  // this rect, its rows laid out one below another, placed below the lines so far, at least as tall as it asked.
  void AddTable(const HtmlNode& node) {
    NewLine();
    const Dimension askedWidth = Dimension::Of(node, u"width");
    const Dimension askedHeight = Dimension::Of(node, u"height");
    const int32_t width = askedWidth.Resolve(width_);
    const int32_t height = askedHeight.Resolve(height_);
    Box table;
    LayoutRect inner(&table, width, height, styles_);
    inner.LayoutTable(node);
    int32_t laidOut = inner.Done(0);
    if (askedHeight.Set() && laidOut < height) {
      laidOut = height;
    }
    table.y = y_;
    table.width = width;
    table.height = laidOut;
    y_ += table.height;
    owner_->children.push_back(std::move(table));
    CreateNewLine();
  }

  // CHtmlLayoutRect::LayoutTableElement: the columns' widths from the cells (a percentage over pixels over none, the
  // larger of two of a kind), the width the cells without one share, then each row.
  void LayoutTable(const HtmlNode& node) {
    styles_.push_back(StyleInside(node, styles_.back()));
    const std::vector<const HtmlNode*> rows = ChildrenOfKind(node, NodeKind::kRow);
    Columns columns;
    for (const HtmlNode* row : rows) {
      const std::vector<const HtmlNode*> cells = ChildrenOfKind(*row, NodeKind::kCell);
      if (cells.size() > columns.widths.size()) {
        columns.widths.resize(cells.size());
      }
      for (size_t index = 0; index < cells.size(); ++index) {
        const Dimension asked = Dimension::Of(*cells[index], u"width");
        Dimension& column = columns.widths[index];
        if (!asked.Set()) {
          continue;
        }
        if (asked.unit == column.unit) {
          column.value = std::max(column.value, asked.value);
        } else if (asked.unit == Dimension::Unit::kPercent || column.unit == Dimension::Unit::kNone) {
          column = asked;
        }
      }
    }
    int32_t fixed = 0;
    for (const Dimension& column : columns.widths) {
      if (column.Set()) {
        fixed += column.Resolve(width_);
      } else {
        ++columns.autoCount;
      }
    }
    columns.autoWidth = width_ - fixed;
    for (const HtmlNode* row : rows) {
      AddTableRow(*row, columns);
    }
    styles_.pop_back();
  }

  // CHtmlLayoutRect::AddTableRow: a new line, the row's cells laid out side by side in a rect as wide as the table and
  // as tall as the row asks (of the table's height) or as the table, the row placed below the rows so far and at least
  // as tall as it asked; then each cell's content moved down to the cell's vertical alignment and the cell made as
  // tall as the row.
  void AddTableRow(const HtmlNode& row, const Columns& columns) {
    NewLine();
    const Dimension askedHeight = Dimension::Of(row, u"height");
    const int32_t height = askedHeight.Resolve(height_);
    Box box;
    LayoutRect inner(&box, width_, height, styles_);
    inner.LayoutRow(row, columns);
    int32_t rowHeight = inner.Done(0);
    if (askedHeight.Set() && rowHeight < height) {
      rowHeight = height;
    }
    box.y = y_;
    box.width = width_;
    box.height = rowHeight;

    styles_.push_back(StyleInside(row, styles_.back()));
    const std::vector<const HtmlNode*> cells = ChildrenOfKind(row, NodeKind::kCell);
    for (size_t index = 0; index < cells.size() && index < box.children.size(); ++index) {
      Box& cell = box.children[index];
      const uint32_t align = StyleInside(*cells[index], styles_.back()).align;
      if ((align & (kHtmlAlignMiddle | kHtmlAlignBottom)) != 0 && rowHeight > cell.height) {
        int32_t shift = rowHeight - cell.height;
        if ((align & kHtmlAlignMiddle) != 0) {
          shift >>= 1;
        }
        for (Box& child : cell.children) {
          child.y += shift;
        }
      }
      cell.height = rowHeight;
    }
    styles_.pop_back();

    y_ += rowHeight;
    owner_->children.push_back(std::move(box));
    CreateNewLine();
  }

  // CHtmlLayoutRect::LayoutTableRowElement: each cell a block in a rect as wide as its columns (colspan) and as tall as
  // the row, side by side; the row as tall as its tallest cell.
  void LayoutRow(const HtmlNode& row, const Columns& columns) {
    styles_.push_back(StyleInside(row, styles_.back()));
    const std::vector<const HtmlNode*> cells = ChildrenOfKind(row, NodeKind::kCell);
    int32_t x = 0;
    int32_t tallest = 0;
    for (size_t column = 0; column < columns.widths.size() && column < cells.size(); ++column) {
      const HtmlNode& node = *cells[column];
      const std::u16string* span = node.Attribute(u"colspan");
      const size_t columnsSpanned = static_cast<size_t>(std::max(1, span != nullptr ? Number(*span) : 1));
      int32_t width = 0;
      for (size_t each = column; each < column + columnsSpanned && each < columns.widths.size(); ++each) {
        width += columns.Width(each, width_);
      }
      Box cell;
      LayoutRect inner(&cell, width, height_, styles_);
      inner.LayoutBlock(node);
      cell.x = x;
      cell.y = y_;
      cell.width = width;
      cell.height = inner.Height();
      tallest = std::max(tallest, cell.height);
      owner_->children.push_back(std::move(cell));
      x += width;
    }
    y_ += tallest;
    styles_.pop_back();
  }

  Box* owner_;
  int32_t width_;
  int32_t height_;
  int32_t y_ = 0;
  std::vector<Line> lines_;
  std::vector<HtmlStyle> styles_;
};

// The text pieces of a laid out tree, in the layout's space.
void CollectRuns(const Box& box, int32_t x, int32_t y, HtmlLayout* out) {
  for (const Box& child : box.children) {
    const int32_t cx = x + child.x;
    const int32_t cy = y + child.y;
    if (child.kind == Box::Kind::kText) {
      if (child.end > child.begin) {
        out->runs.push_back(HtmlRun{child.node->text.substr(child.begin, child.end - child.begin), cx, cy, child.width, child.height, child.style});
      }
    } else if (child.kind == Box::Kind::kBlock) {
      CollectRuns(child, cx, cy, out);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// The control
// ---------------------------------------------------------------------------------------------------------------------

HtmlState& StateOf(Element* element) {
  if (element->html == nullptr) {
    element->html = std::make_shared<HtmlState>();
  }
  return *element->html;
}

// The html laid out for a box, again only when the text or the box changed.
const HtmlLayout& Laid(HtmlState& state, std::u16string_view text, int32_t width, int32_t height) {
  if (state.source != text || state.width != width || state.height != height) {
    state.source = std::u16string(text);
    state.width = width;
    state.height = height;
    state.layout = LayoutHtml(text, width, height);
  }
  return state.layout;
}

bool IsHtmlControl(const Element* element) {
  return ElementIsA(element, BuiltIn(BuiltInKind::kHtmlControl));
}

Element* AsHtmlControl(uiXuiHandle handle) {
  Element* element = ElementOf(handle);
  return IsHtmlControl(element) ? element : nullptr;
}

// A child of the control's visual by its id (OnSkinChangedMessage finds ScrollUp, ScrollDown and HtmlPresenter so);
// null without one.
Element* VisualChildOf(const Element* control, std::u16string_view id) {
  if (control->children.empty() || !ElementIsA(control->children.front(), BuiltIn(BuiltInKind::kVisual))) {
    return nullptr;
  }
  for (Element* child : control->children.front()->children) {
    if (child->id == id) {
      return child;
    }
  }
  return nullptr;
}

// The control's presenter (OnSkinChangedMessage): its visual's child HtmlPresenter. Null without one, when the control
// shows nothing.
Element* PresenterOf(const Element* control) {
  return VisualChildOf(control, u"HtmlPresenter");
}

// XuiControlSetScrollEndState (826D46C8) on a scroll end, when there is one.
void SetScrollEnd(Element* scrollEnd, int32_t value) {
  if (scrollEnd == nullptr) {
    return;
  }
  int32_t data[1] = {value};
  uiXuiMessage_s msg{};
  uiXuiMessageInit(&msg, kXmSetScrollEndState);
  msg.data = data;
  msg.dataSize = sizeof(data);
  Send(scrollEnd, &msg);
}

// CXuiHtmlControl::UpdateScrollEnds (82945088): ScrollUp shows more above once scrolled from the top and ScrollDown more
// below until the end; an end showing scrolling (2) keeps it unless forced. An end is told only when its state changes.
// The visual's ScrollBar is not kept natively (no game visual has one).
void UpdateScrollEnds(Element* control, bool force) {
  HtmlState& state = StateOf(control);
  int32_t up = state.upState;
  if (state.position <= 0) {
    up = 0;
  } else if (force || state.upState != 2) {
    up = 1;
  }
  int32_t down = state.downState;
  if (state.position >= state.maxPosition) {
    down = 0;
  } else if (force || state.downState != 2) {
    down = 1;
  }
  if (Element* scrollDown = VisualChildOf(control, u"ScrollDown"); scrollDown != nullptr && down != state.downState) {
    state.downState = down;
    SetScrollEnd(scrollDown, down);
  }
  if (Element* scrollUp = VisualChildOf(control, u"ScrollUp"); scrollUp != nullptr && up != state.upState) {
    state.upState = up;
    SetScrollEnd(scrollUp, up);
  }
}

// The control's html laid out in its presenter's box; null without a presenter.
const HtmlLayout* ControlLayout(Element* control) {
  const Element* presenter = PresenterOf(control);
  if (presenter == nullptr) {
    return nullptr;
  }
  return &Laid(StateOf(control), control->text, static_cast<int32_t>(presenter->width), static_cast<int32_t>(presenter->height));
}

int32_t LineHeightOf(const Element* control) {
  return static_cast<int32_t>(WordProp(control, u"LineHeight", kDefaultLineHeight));
}

// CXuiHtmlControl::UpdateScrollRange: the farthest it scrolls, the content's height less the presenter's; the scroll
// pulled back within it.
void UpdateScrollRange(Element* control) {
  HtmlState& state = StateOf(control);
  state.maxPosition = 0;
  const HtmlLayout* layout = ControlLayout(control);
  const Element* presenter = PresenterOf(control);
  if (layout == nullptr || presenter == nullptr) {
    return;
  }
  state.maxPosition = std::max(0, layout->contentHeight - static_cast<int32_t>(presenter->height));
  state.position = std::min(state.position, state.maxPosition);
}

// CXuiHtmlControl::StopScrolling.
void StopScrolling(Element* control) {
  HtmlState& state = StateOf(control);
  if (state.scrolling == 0) {
    return;
  }
  state.direction = 0;
  state.scrolling = 0;
  state.velocity = 0.0f;
  state.exactPosition = static_cast<float>(state.position);
  KillTimer(control->Outer(), kScrollTimer);
}

// CXuiHtmlControl::SetVScrollTarget: the target on a whole line in the scroll's direction, within the range.
void SetVScrollTarget(Element* control, int32_t target, int32_t direction) {
  HtmlState& state = StateOf(control);
  const int32_t line = LineHeightOf(control);
  state.target = target;
  if (direction != 0 && line > 0 && target % line != 0) {
    state.target = (target / line + (direction > 0 ? 1 : 0)) * line;
  }
  state.target = std::clamp(state.target, 0, state.maxPosition);
}

// CXuiHtmlControl::VScrollBy(pixels, factor): a smooth scroll by that many pixels begun at the control's speed, its
// target on a whole line.
void VScrollBy(Element* control, int32_t pixels, float factor) {
  if (pixels == 0 || PresenterOf(control) == nullptr) {
    return;
  }
  UpdateScrollRange(control);
  HtmlState& state = StateOf(control);
  uiXuiSetTimer(control->Outer(), kScrollTimer, kScrollTimerMs);
  state.lastTick = platform::GameNow();
  state.scrolling = pixels > 0 ? kScrollingDown : kScrollingUp;
  state.direction = pixels > 0 ? 1 : -1;
  state.exactPosition = static_cast<float>(state.position);
  const float velocity = static_cast<float>(LineHeightOf(control)) * state.speed * factor;
  state.velocity = pixels > 0 ? velocity : -velocity;
  SetVScrollTarget(control, state.position + pixels, state.direction);
}

// CXuiHtmlControl::OnTimer: the scroll moved on by the time since the last run (33 ms at most) at its speed, which
// grows by its acceleration up to its most; at the target it stops.
void OnScrollTimer(Element* control) {
  HtmlState& state = StateOf(control);
  const platform::Ticks now = platform::GameNow();
  const float milliseconds = std::min(static_cast<float>(platform::TicksToSeconds(now - state.lastTick) * 1000.0), kLongestTimerStep);
  state.lastTick = now;
  state.direction = static_cast<int32_t>(state.velocity);
  state.exactPosition += milliseconds * 0.001f * state.velocity;
  state.position = static_cast<int32_t>(state.exactPosition);
  const bool arrived = state.velocity >= 0.0f ? state.position >= state.target : state.position <= state.target;
  if (arrived) {
    state.position = state.target;
    StopScrolling(control);
    UpdateScrollEnds(control, true);
    return;
  }
  // The end in the scroll's direction shows scrolling while it moves.
  const bool up = state.velocity < 0.0f;
  int32_t& moving = up ? state.upState : state.downState;
  if (Element* scrollEnd = VisualChildOf(control, up ? u"ScrollUp" : u"ScrollDown"); scrollEnd != nullptr && moving != 2) {
    moving = 2;
    SetScrollEnd(scrollEnd, 2);
  }
  UpdateScrollEnds(control, false);
  const float fastest = static_cast<float>(LineHeightOf(control)) * state.maxSpeed;
  const float faster = state.acceleration * state.velocity + state.velocity;
  if (state.velocity > 0.0f) {
    state.velocity = std::min(fastest, faster);
  } else if (state.velocity < 0.0f) {
    state.velocity = std::max(-fastest, faster);
  }
}

// CXuiHtmlControl::OnVScroll: the scroll stopped and set where it is told.
void SetScrollPosition(Element* control, int32_t position) {
  StopScrolling(control);
  StateOf(control).position = position;
  UpdateScrollEnds(control, false);
}

// XM_SET_SMOOTH_SCROLL: vertical only, every speed above 0 and the acceleration 0 or more.
bool SetSmoothScroll(Element* control, const uiXuiSmoothScroll_s& data) {
  if (data.orientation != 0 || data.end <= 0.0f || data.speed <= 0.0f || data.start < 0.0f) {
    return false;
  }
  HtmlState& state = StateOf(control);
  state.maxSpeed = data.end;
  state.speed = data.speed;
  state.acceleration = data.start;
  return true;
}

// The runs of a layout drawn in the element's box, scrolled up by `scroll` pixels; what lies outside the box's height
// is not drawn (CHtmlElement::Render skips it, the font renderer clips what is partly inside).
void DrawRuns(const HtmlLayout& layout, int32_t scroll, float height, const DrawState& state) {
  for (const HtmlRun& run : layout.runs) {
    const int32_t top = run.y - scroll;
    if (static_cast<float>(top + run.height) <= 0.0f || static_cast<float>(top) >= height) {
      continue;
    }
    const uint32_t colour = ModulateColour(run.style.colour, state.colourFactor);
    DrawTextRun(run.text, static_cast<float>(run.x), static_cast<float>(top), run.style.pointSize, colour, run.style.dropShadow, 0.0f, height, state);
  }
}

}  // namespace

// Xui::XUIFONT::IsBreakChar (826DF520): the plain text layout's rule, over the same table as the html's. Beside the html
// rule it keeps a number's separators (",.:" and their full width forms before a digit) together, breaks after a
// closing quote before kana or CJK, and, for Hangul under a style that asks for it, breaks only after spaces.
bool TextMayBreakBefore(char16_t ch, char16_t previous, uint32_t style) {
  const auto isSpace = [](char16_t c) { return c == u' ' || c == 0x3000; };
  if (isSpace(ch) && isSpace(previous)) {
    return true;
  }
  const bool separator = previous == u',' || previous == 0xFF0C || previous == u'.' || previous == 0xFF0E || previous == u':' || previous == 0xFF1A;
  if (separator && ((ch >= u'0' && ch <= u'9') || (ch >= 0xFF10 && ch <= 0xFF19))) {
    return false;
  }
  if (previous == 0x2019 && ch >= 0x3040) {
    return true;
  }
  const BreakInfo before = BreakInfoOf(previous);
  if (before.noEnd) {
    return false;
  }
  const BreakInfo at = BreakInfoOf(ch);
  const bool hangulBySpaces = ((style & 0x400) != 0 && (style & 0x40000) != 0) || ((style & 0x200) != 0 && (style & 0x100000) != 0) || ((style & 0x100) != 0 && (style & 0x10000) != 0);
  const bool hangul = (ch >= 0x1100 && ch <= 0x11FF) || (ch >= 0x3130 && ch <= 0x318F) || (ch >= 0xAC00 && ch <= 0xD7A3);
  if (hangulBySpaces && hangul) {
    if (isSpace(previous)) {
      return !at.noBegin;
    }
  } else if (isSpace(previous) || (previous >= 0x3040 && previous < 0xF000) || previous >= 0xFF66) {
    return !at.noBegin;
  }
  return before.noBegin && !at.noBegin;
}

HtmlLayout LayoutHtml(std::u16string_view html, int32_t width, int32_t height) {
  const HtmlNode root = HtmlReader(html).Read();
  Box box;
  LayoutRect rect(&box, width, height, {HtmlStyle{}});
  for (const HtmlNode& child : root.children) {
    rect.Add(child);
  }
  HtmlLayout layout;
  layout.contentHeight = rect.Done(0);
  CollectRuns(box, 0, 0, &layout);
  return layout;
}

bool HtmlControlMessage(Element* element, uiXuiMessage_s* msg) {
  switch (msg->id) {
    case kXmSetSourceText: {
      // CXuiHtmlControl::OnSetSourceText: a new text is shown from the top. The control's own text is kept by
      // XuiControl (the message goes on to it).
      const auto* data = static_cast<const uiXuiSourceTextData_s*>(msg->data.get());
      const auto* text = static_cast<const char16_t*>(data->text.get());
      if (data->isItemData == 0 && data->index == 0 && element->text != (text != nullptr ? std::u16string_view(text) : std::u16string_view())) {
        StopScrolling(element);
        HtmlState& state = StateOf(element);
        state.position = 0;
        state.target = 0;
      }
      return false;
    }
    case kXmGetContentDims: {
      // CXuiHtmlControl::OnGetContentDims: the presenter's width, the content's height, the width again and the
      // presenter's height; zeros without a presenter.
      auto* dims = static_cast<uiXuiContentDims_s*>(msg->data.get());
      *dims = {};
      const Element* presenter = PresenterOf(element);
      if (const HtmlLayout* layout = ControlLayout(element); layout != nullptr && presenter != nullptr) {
        UpdateScrollRange(element);
        dims->unknown_00 = static_cast<int32_t>(presenter->width);
        dims->height = layout->contentHeight;
        dims->unknown_08 = static_cast<int32_t>(presenter->width);
        dims->width = static_cast<int32_t>(presenter->height);
      }
      return true;
    }
    case kXmVScroll:
      SetScrollPosition(element, *static_cast<const int32_t*>(msg->data.get()));
      return true;
    case kXmSetSmoothScroll:
      SetSmoothScroll(element, *static_cast<const uiXuiSmoothScroll_s*>(msg->data.get()));
      return true;
    case kXmGetSmoothScroll: {
      auto* data = static_cast<uiXuiSmoothScroll_s*>(msg->data.get());
      const HtmlState& state = StateOf(element);
      data->enable = 1;
      data->speed = state.speed;
      data->start = state.acceleration;
      data->end = state.maxSpeed;
      return true;
    }
    case kXmTimer:
      if (*static_cast<const uint32_t*>(msg->data.get()) != kScrollTimer) {
        return false;
      }
      OnScrollTimer(element);
      return true;
    default:
      return false;
  }
}

bool HtmlElementMessage(Element* element, uiXuiMessage_s* msg) {
  // CXuiHtmlElement::DispatchMessageMap: the source text set and asked for (only the element's own, not an item's).
  if (msg->id != kXmSetSourceText && msg->id != kXmGetSourceText) {
    return false;
  }
  if (msg->id == kXmGetSourceText) {
    auto* data = static_cast<uiXuiSourceData_s*>(msg->data.get());
    if (data->item != 0 || data->index != 0) {
      return false;
    }
    data->text = element->text.c_str();
    return true;
  }
  const auto* data = static_cast<const uiXuiSourceTextData_s*>(msg->data.get());
  if (data->item != 0 || data->index != 0) {
    return false;
  }
  const auto* text = static_cast<const char16_t*>(data->text.get());
  element->text = text != nullptr ? std::u16string(text) : std::u16string();
  return true;
}

void DrawHtmlPresenter(const Element* presenter, const DrawState& state) {
  Element* control = presenter->parent;
  while (control != nullptr && !ElementIsA(control, BuiltIn(BuiltInKind::kControl))) {
    control = control->parent;
  }
  if (!IsHtmlControl(control)) {
    return;
  }
  const HtmlLayout* layout = ControlLayout(control);
  if (layout == nullptr) {
    return;
  }
  UpdateScrollRange(control);
  // A new text's scroll ends set with force, as OnSetSourceText does once the text is laid out (natively the text
  // reaches the control after its own message handler, so the first draw of it does this).
  if (HtmlState& html = StateOf(control); html.endsSource != control->text) {
    html.endsSource = control->text;
    UpdateScrollEnds(control, true);
  }
  DrawRuns(*layout, StateOf(control).position, presenter->height, state);
}

void DrawHtmlElement(const Element* element, const DrawState& state) {
  Element* self = ElementOf(element->Outer());  // the same element, its layout cache writable
  if (self == nullptr) {
    return;
  }
  const HtmlLayout& layout = Laid(StateOf(self), self->text, static_cast<int32_t>(self->width), static_cast<int32_t>(self->height));
  DrawRuns(layout, 0, self->height, state);
}

}  // namespace runtime

// ---------------------------------------------------------------------------------------------------------------------
// The html service calls
// ---------------------------------------------------------------------------------------------------------------------

using namespace runtime;

// XuiHtmlRegister and XuiHtmlUnregister: the html classes are built in natively.
int32_t uiXuiHtmlRegister() {
  return kXuiOk;
}

int32_t uiXuiHtmlUnregister() {
  return kXuiOk;
}

// XuiHtmlSetText: the control's source text, shown from the top.
int32_t uiXuiHtmlSetText(uiXuiHandle html, const char16_t* text) {
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  SetScrollPosition(control, 0);
  control->text = text != nullptr ? std::u16string(text) : std::u16string();
  return kXuiOk;
}

// The control's content size: the presenter's width and the html's height.
int32_t uiXuiHtmlGetContentDims(uiXuiHandle html, float* width, float* height) {
  *width = 0.0f;
  *height = 0.0f;
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  const Element* presenter = PresenterOf(control);
  if (const HtmlLayout* layout = ControlLayout(control); layout != nullptr && presenter != nullptr) {
    *width = presenter->width;
    *height = static_cast<float>(layout->contentHeight);
  }
  return kXuiOk;
}

int32_t uiXuiHtmlSetVScrollPos(uiXuiHandle html, int32_t position) {
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  SetScrollPosition(control, position);
  return kXuiOk;
}

// XuiHtmlControlVScrollBy(hObj, pixels) (8293CA20): a smooth scroll by that many pixels at the control's speed.
int32_t uiXuiHtmlControlVScrollBy(uiXuiHandle html, int32_t lines) {
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  VScrollBy(control, lines, 1.0f);
  return kXuiOk;
}

// XuiHtmlControlSetSmoothScroll(hObj, orientation, enable, speed, start): the speed it starts at and grows to, as the
// message's (its end the starting speed).
int32_t uiXuiHtmlControlSetSmoothScroll(uiXuiHandle html, uint32_t type, uint32_t enable, float speed, float startDelay) {
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  uiXuiSmoothScroll_s data{};
  data.orientation = type;
  data.enable = enable;
  data.speed = speed;
  data.start = startDelay;
  data.end = speed;
  return SetSmoothScroll(control, data) ? kXuiOk : kXuiInvalidArg;
}

// XuiHtmlControlGetVScrollInfo (8293CA78) under the journal's declaration: the farthest it scrolls, where it is, and
// the presenter's height, in pixels.
int32_t uiXuiHtmlControlGetVScrollInfo(uiXuiHandle html, int32_t* lines, int32_t* top, int32_t* visible) {
  *lines = 0;
  *top = 0;
  *visible = 0;
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  UpdateScrollRange(control);
  const HtmlState& state = StateOf(control);
  *lines = state.maxPosition;
  *top = state.position;
  const Element* presenter = PresenterOf(control);
  *visible = presenter != nullptr ? static_cast<int32_t>(presenter->height) : 0;
  return kXuiOk;
}

// XuiHtmlControlGetVScrollInfo (8293CA78, CXuiHtmlControl::GetVScrollInfo): whether it is scrolling, where it is, its
// target, its direction and the farthest it scrolls.
int32_t uiXuiHtmlControlGetVScrollInfo(uiXuiHandle html, uiXuiHtmlScrollInfo_s* info) {
  *info = {};
  Element* control = AsHtmlControl(html);
  if (control == nullptr) {
    return kBadHandle;
  }
  UpdateScrollRange(control);
  const HtmlState& state = StateOf(control);
  info->busy = state.scrolling != 0 ? 1u : 0u;
  info->position = state.position;
  info->unknown_08 = state.target;
  info->unknown_0C = state.direction;
  info->lastPosition = state.maxPosition;
  return kXuiOk;
}

}  // namespace detip::native::ui
