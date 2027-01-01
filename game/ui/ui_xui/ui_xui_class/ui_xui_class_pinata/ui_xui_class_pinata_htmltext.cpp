// ui_xui_class_pinata_htmltext, native: XuiHTMLText, the html text the game builds for its XUI text elements: [TOKEN]
// icon tokens expanded to glyphs drawn from textures, [COLOUR] tokens to the style sheet's colour tags, <tags> dropped,
// and the XDK source text helpers stage 1 inlined.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kXmSetSourceText = 2016;
constexpr uint32_t kDiscardAll = 5;

constexpr char16_t kTokenOpen = u'[';
constexpr char16_t kTokenClose = u']';
constexpr char16_t kTagOpen = u'<';
constexpr char16_t kTagClose = u'>';

// The glyphs: the button icons from U+E000 (the [A] token's first), a pinata tag's icon at tag + U+E01D, and '!' for a
// token that names nothing.
constexpr uint32_t kGlyphFirst = 0xE000;
constexpr uint32_t kGlyphTagFirst = 0xE01D;
constexpr int32_t kGlyphButtonA = -8192;  // U+E000 in the low half
constexpr int32_t kGlyphButtonB = -8191;  // U+E001, the glyph of the first icon token after [A]
constexpr int32_t kTagGlyphBase = -8163;  // a tag's glyph is the tag plus 0xE01D, in the low half
constexpr uint32_t kNoGlyph = 33;
constexpr int32_t kTagAlwaysShown = 499;

// The style sheet's strings _MeInitGlyphSubs reads: per wrap style a prefix of 160 characters and a postfix of 60
// (0x83DC2610 and 0x83DC3010, nine of each), and ten colour tags of 12 characters (0x83DC33D0, 24 bytes apart).
constexpr uint32_t kWrapStyles = 9;
constexpr uint32_t kWrapPrefixChars = 160;
constexpr uint32_t kWrapPostfixChars = 60;
constexpr uint32_t kColourTags = 10;
constexpr uint32_t kColourTagChars = 12;
constexpr uint32_t kButtonGlyphs = 29;
constexpr uint32_t kAidSize = 8;

enum ColourTag : uint32_t {
  kColourWhite = 0,
  kColourBlack = 1,
  kColourRed = 2,
  kColourBlue = 3,
  kColourGreen = 4,
  kColourYellow = 5,
  kColourBrown = 6,
  kColourPink = 7,
  kColourGrey = 8,
  kColourYellowyBrown = 9,
};

// The module's statics: the XuiHTMLText objects alive (0x83DC25F8), the style sheet strings, the asset ids of the
// glyph textures (0x83DC34C0), the icon list (0x83DC25FC) and its ready flag (0x83DC25F4). Arena objects made on first
// use, so the icon list's blocks may be pointed at.
struct HtmlTextStatics {
  uint32_t count;
  char16_t wrapPrefixes[kWrapStyles][kWrapPrefixChars];
  char16_t wrapPostfixes[kWrapStyles][kWrapPostfixChars];
  char16_t colourTags[kColourTags][kColourTagChars];
  uint8_t buttonAids[kButtonGlyphs][kAidSize];
  ds::dsList2_s iconList;
  uint32_t ready;
  char16_t empty[1];  // the empty text (0x82119F44) a cleared element is sent
};

HtmlTextStatics* Statics() {
  static HtmlTextStatics* const statics = NewArray<HtmlTextStatics>(1);
  return statics;
}

// The colour tokens and the style sheet tags that replace them.
struct ColourToken {
  const char16_t* name;
  ColourTag tag;
};
constexpr ColourToken kColourTokens[] = {
    {u"RED", kColourRed},
    {u"WHITE", kColourWhite},
    {u"BLACK", kColourBlack},
    {u"GREEN", kColourGreen},
    {u"BLUE", kColourBlue},
    {u"YELLOW", kColourYellow},
    {u"BROWN", kColourBrown},
    {u"PINK", kColourPink},
    {u"GREY", kColourGrey},
    {u"YELLOWY_BROWN", kColourYellowyBrown},
};

// The icon tokens after [A], whose glyphs follow U+E000 in order (U+E001 to U+E01C).
constexpr const char16_t* kIconTokens[] = {
    u"B", u"X", u"Y", u"BACK", u"SAVING", u"LS", u"RS", u"HEART", u"DPAD", u"DPAD_UP", u"DPAD_DOWN", u"DPAD_LEFT", u"DPAD_RIGHT", u"LT",
    u"RT", u"LB", u"RB", u"START", u"LOATHER", u"FAMOUS", u"STAR", u"SUPERSTAR", u"CLOUD", u"BRONZE_MEDAL", u"SILVER_MEDAL", u"GOLD_MEDAL", u"LOATHERORANGE", u"MAX_CANDIOSITY",
};

// The style sheet strings _MeInitGlyphSubs reads: each tag (mangled with the "html" prefix) into its buffer. kind 0 a
// wrap prefix, 1 a wrap postfix, 2 a colour tag.
struct StyleString {
  const char* tag;
  uint32_t kind;
  uint32_t index;
};
constexpr StyleString kStyleStrings[] = {
    {"speech_prefix", 0, 0},
    {"journal_prefix", 0, 1},
    {"lobbySlotAnimalName_prefix", 0, 2},
    {"lobbySlotAnimalSpecies_prefix", 0, 3},
    {"lobbySlotPlayerName_prefix", 0, 4},
    {"lobbySlotPlayerMotto_prefix", 0, 5},
    {"name_prefix", 0, 6},
    {"credits_prefix", 0, 7},
    {"speech_postfix", 1, 0},
    {"journal_postfix", 1, 1},
    {"lobbySlotAnimalName_postfix", 1, 2},
    {"lobbySlotAnimalSpecies_postfix", 1, 3},
    {"lobbySlotPlayerName_postfix", 1, 4},
    {"lobbySlotPlayerMotto_postfix", 1, 5},
    {"name_postfix", 1, 6},
    {"credits_postfix", 1, 7},
    {"white", 2, kColourWhite},
    {"black", 2, kColourBlack},
    {"red", 2, kColourRed},
    {"green", 2, kColourGreen},
    {"blue", 2, kColourBlue},
    {"yellow", 2, kColourYellow},
    {"brown", 2, kColourBrown},
    {"pink", 2, kColourPink},
    {"grey", 2, kColourGrey},
    {"yellowybrown", 2, kColourYellowyBrown},
};

// The glyph textures, in glyph order from U+E000.
constexpr const char* kButtonTextureNames[kButtonGlyphs] = {
    "buttontex_a", "buttontex_b", "buttontex_x", "buttontex_y", "buttontex_back", "savingtex", "buttontex_ls", "buttontex_rs", "buttontex_heart", "buttontex_dpad",
    "buttontex_dpadup", "buttontex_dpaddown", "buttontex_dpadleft", "buttontex_dpadright", "buttontex_lt", "buttontex_rt", "buttontex_lb", "buttontex_rb", "buttontex_start",
    "buttontex_loather", "buttontex_famous", "buttontex_star", "buttontex_superstar", "buttontex_cloud", "buttontex_bronzemedal", "buttontex_silvermedal",
    "buttontex_goldmedal", "buttontex_loatherorange", "floaticon_maxcandiosity",
};

ds::dsList2_s* IconList() {
  return &Statics()->iconList;
}

// An unused glyph texture let go: its substitution removed from the font, its unit closed and its entry taken out of
// the icon list (the inlined dsList2Remove: the later entries moved down over it).
void ReleaseGlyphTexture(uiTextIcon_s* icon, uint32_t glyph) {
  uiXuiRemoveGlyphSubstitution(glyph);
  icon->glyph = 0;
  asset::assetManCloseUnitX(asset::meFindUnitByData(icon->texture));
  icon->texture = nullptr;
  ds::dsList2_s* list = IconList();
  uint8_t* at = reinterpret_cast<uint8_t*>(icon);
  uint8_t* last = list->top - list->blockSize;
  if (at < last) {
    std::memmove(at, at + list->blockSize, static_cast<size_t>(last - at));
  }
  list->top -= list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize - 1);
}

}  // namespace

// XuiHTMLText::XuiHTMLText(this): an empty html text, counted, with room for 4 glyph substitutions. Returns this.
uiXuiHtmlText_s* XuiHTMLText__XuiHTMLText(uiXuiHtmlText_s* self) {
  HtmlTextStatics* statics = Statics();
  self->html[0] = 0;
  ++statics->count;
  ds::dsList2ConstructX(&self->glyphs, static_cast<int32_t>(sizeof(uint16_t)), 4, 0);
  self->element = 0;
  self->source = nullptr;
  return self;
}
DETIP_NATIVE(sub_825BD070, XuiHTMLText__XuiHTMLText);

// XuiHTMLText::dtor(this): its glyph textures given up (unless an element still shows it), its substitutions destroyed,
// the count dropped and its copy of the text freed.
void XuiHTMLText__dtor(uiXuiHtmlText_s* self) {
  if (self->element == 0) {
    XuiHTMLText___MeClearTextureCache(self);
  }
  ds::dsList2Destruct(&self->glyphs);
  char16_t* source = self->source;
  HtmlTextStatics* statics = Statics();
  --statics->count;
  if (source != nullptr) {
    gl::glMemFree(source);
    self->source = nullptr;
  }
}
DETIP_NATIVE(sub_825BD0D8, XuiHTMLText__dtor);

// XuiHTMLText::ClearXuiElementText(hObj, text): an XM_SET_SOURCE_TEXT with the text (a string or an html text) sent to
// the element's outer object. The send's HRESULT.
int32_t XuiHTMLText__ClearXuiElementText(uiXuiHandle object, const void* text) {
  uiXuiMessage_s msg;
  uiXuiSetSourceText_s data;
  XuiMessageSetSourceText(&msg, &data, 0, 0, 0, text);
  return uiXuiSendMessage(uiXuiGetOuter(object), &msg);
}
DETIP_NATIVE(sub_825BE5F8, XuiHTMLText__ClearXuiElementText);

// XuiMessageSetSourceText(msg, data, iItem, iData, bItemData, szText): an XM_SET_SOURCE_TEXT message with its data;
// only the text is kept (the item, its index and the item data flag are cleared).
void XuiMessageSetSourceText(uiXuiMessage_s* msg, uiXuiSetSourceText_s* data, int32_t item, int32_t index, uint32_t isItemData, const void* text) {
  XuiMessageSourceText(msg);
  XuiMessageExtra40(msg, data);
  data->text = text;
  data->item = 0;
  data->index = 0;
  data->isItemData = 0;
}
DETIP_NATIVE(sub_825BE650, XuiMessageSetSourceText);

// XuiHtmlSetText(hObj): an empty source text sent to the element's outer object. The send's HRESULT.
int32_t XuiHtmlSetText(uiXuiHandle object) {
  uiXuiMessage_s msg;
  uiXuiSetSourceText_s data;
  XuiMessageSetSourceTextEmpty(&msg, &data);
  return uiXuiSendMessage(uiXuiGetOuter(object), &msg);
}
DETIP_NATIVE(sub_825F0ED8, XuiHtmlSetText);

// XuiMessageSetSourceText(msg, data), the copy with an empty text: an XM_SET_SOURCE_TEXT message with its data.
void XuiMessageSetSourceTextEmpty(uiXuiMessage_s* msg, uiXuiSetSourceText_s* data) {
  uiXuiMessageInit(msg, kXmSetSourceText);
  uiXuiMessageExtra(msg, data, sizeof(uiXuiSetSourceText_s));
  data->item = 0;
  data->text = Statics()->empty;
  data->index = 0;
  data->isItemData = 0;
}
DETIP_NATIVE(sub_825F0F30, XuiMessageSetSourceTextEmpty);

// uiTextExpandIconTokens(html, text, maxChars, wrap, wrapStyle, refresh): the html of `text` (a copy kept as its
// source): <tags> dropped, [COLOUR] tokens replaced by the style sheet's colour tags, other [TOKEN]s by their glyph
// (its texture opened once and counted in the icon list, the glyph kept in the html's substitutions), and the text cut
// with "..." past maxChars. With `wrap` the text sits between the wrap style's prefix and postfix and only [ tokens
// count. With `refresh` the element showing the html gets it. Stage 1 returns whatever its last call left in r3 (the
// guide text's OnCloseHide passes it on); natively that is the send's result when the element is refreshed, else 0.
uint32_t uiTextExpandIconTokens(uiXuiHtmlText_s* html, const char16_t* text, uint32_t maxChars, uint32_t wrap, uint32_t wrapStyle, uint32_t refresh) {
  HtmlTextStatics* statics = Statics();
  uint32_t last = 0;
  XuiHTMLText___MeClearTextureCache(html);
  const auto append = [html](const char16_t* source) { libcmt::wcsncat_s(html->html, kHtmlTextChars, source, kHtmlTextChars - 1); };
  if (text == nullptr || text[0] == 0) {
    html->html[0] = 0;
  } else {
    if (html->source != nullptr) {
      gl::glMemFree(html->source);
      html->source = nullptr;
    }
    const uint32_t length = static_cast<uint32_t>(xapi::lstrlenW(text));
    char16_t* buffer = static_cast<char16_t*>(gl::glMemAlloc(((length + 1) * sizeof(char16_t)) & 0xFFFFFFFEu));
    html->source = buffer;
    libcmt::wcsncpy_s(buffer, length + 1, text, length);
    if (wrap != 0) {
      libcmt::wcsncpy_s(html->html, kHtmlTextChars, statics->wrapPrefixes[wrapStyle], kHtmlTextChars - 1);
    } else {
      html->html[0] = 0;
    }
    char16_t* const copy = html->source;
    char16_t* segment = copy;
    char16_t* cursor = copy;
    do {
      const char16_t c = *cursor;
      const bool token = wrap != 0 ? c == kTokenOpen : (c == kTokenOpen || c == kTagOpen);
      if (!token) {
        ++cursor;
        if (maxChars != 0 && maxChars < static_cast<uint32_t>(cursor - copy) && *cursor != 0) {
          *cursor = 0;
          append(segment);
          append(u"...");
          segment = cursor;
        }
        continue;
      }
      if (c == kTagOpen) {
        char16_t* close = libcmt::wcschr(cursor, kTagClose);
        *cursor = 0;
        if (close == nullptr) {
          // Stage 1 writes the terminator through the null it found and reads on from guest address 2; natively the
          // text ends here.
          append(segment);
          segment = nullptr;
          cursor = nullptr;
          break;
        }
        cursor = close + 1;
        *close = 0;
        append(segment);
        segment = cursor;
        continue;
      }
      char16_t* close = libcmt::wcschr(cursor, kTokenClose);
      *cursor = 0;
      if (close == nullptr) {
        // As for a tag without its end: natively the text ends here.
        append(segment);
        segment = nullptr;
        cursor = nullptr;
        break;
      }
      *close = 0;
      const char16_t* argument = cursor + 1;
      cursor = close + 1;
      append(segment);
      if (XuiHTMLText___MeAppendHTMLArg(html, argument, html->html, kHtmlTextChars) == 0) {
        int32_t glyph = kGlyphButtonA;
        if (libcmt::wcscoll(argument, u"A") != 0) {
          glyph = XuiHTMLText___MeGetEncodedWCHARForHTMLArg(argument);
        }
        const char16_t glyphText[2] = {static_cast<char16_t>(glyph), 0};
        const uint32_t glyph16 = static_cast<uint32_t>(glyph) & 0xFFFF;
        if (glyph16 != kNoGlyph) {
          bool known = false;
          ds::dsList2_s* icons = IconList();
          uint8_t* const iconsEnd = icons->top;
          for (uint8_t* at = icons->base; at < iconsEnd; at += sizeof(uiTextIcon_s)) {
            uiTextIcon_s* icon = reinterpret_cast<uiTextIcon_s*>(at);
            if (glyph16 == icon->glyph) {
              ++icon->uses;
              known = true;
              break;
            }
          }
          if (!known) {
            uiTextIcon_s* icon = static_cast<uiTextIcon_s*>(ds::dsList2Insert(icons));
            uint8_t aid[kAidSize];
            XuiHTMLText___MeGetAidForGlyph(html, glyph, aid);
            icon->glyph = static_cast<uint16_t>(glyph);
            icon->uses = 1;
            icon->texture = asset::assetManOpen_821D1CD0(aid);
            uiXuiRegisterTextIcon(static_cast<uint32_t>(glyph), uiTextIconGetTexture, nullptr);
          }
          uint16_t* substitution = static_cast<uint16_t*>(ds::dsList2Insert(&html->glyphs));
          *substitution = static_cast<uint16_t>(glyph);
          append(glyphText);
        }
      }
      segment = cursor;
    } while (cursor != nullptr && *cursor != 0);
    if (segment != nullptr && *segment != 0) {
      append(segment);
    }
    if (wrap != 0) {
      append(statics->wrapPostfixes[wrapStyle]);
    }
  }
  if (refresh != 0) {
    const uiXuiHandle element = html->element;
    if (element != 0) {
      last = static_cast<uint32_t>(XuiHTMLText__ClearXuiElementText(element, html));
    }
  }
  return last;
}
DETIP_NATIVE(sub_825BD148, uiTextExpandIconTokens);

// XuiHTMLText::_MeAppendHTMLArg(this, arg, html, size): a colour token's style sheet tag appended to the html. Returns
// 1 for a colour token, else 0.
uint32_t XuiHTMLText___MeAppendHTMLArg(uiXuiHtmlText_s* self, const char16_t* argument, char16_t* html, uint32_t size) {
  for (const ColourToken& colour : kColourTokens) {
    if (libcmt::wcscoll(argument, colour.name) == 0) {
      libcmt::wcsncat_s(html, kHtmlTextChars, Statics()->colourTags[colour.tag], kHtmlTextChars - 1);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825BD4A8, XuiHTMLText___MeAppendHTMLArg);

// XuiHTMLText::_MeGetEncodedWCHARForHTMLArg(arg): the glyph of an icon token (U+E001 on, in the low half of a negative
// value), else of a pinata tag's short name (tag + U+E01D) when the tag is usable or 499, else '!' (33).
int32_t XuiHTMLText___MeGetEncodedWCHARForHTMLArg(const char16_t* argument) {
  int32_t glyph = kGlyphButtonB;
  for (const char16_t* name : kIconTokens) {
    if (libcmt::wcscoll(argument, name) == 0) {
      return glyph;
    }
    ++glyph;
  }
  char* shortName = uiNameBuffer();
  gl::glStringUnicodeConvertUnicode2Ansi(shortName, argument, kUiTextBufferSize);
  const int32_t tag = support::supportPinataTagGetFromShortName(shortName);
  if (support::supportPinataTagIsUsable(tag) == 0 && tag != kTagAlwaysShown) {
    return static_cast<int32_t>(kNoGlyph);
  }
  return static_cast<int32_t>(static_cast<uint32_t>(tag + 65536 + kTagGlyphBase) & 0xFFFF);
}
DETIP_NATIVE(sub_825BD680, XuiHTMLText___MeGetEncodedWCHARForHTMLArg);

// XuiHTMLText::_MeGetAidForGlyph(this, glyph, aid): the asset id of a glyph's texture: a button glyph's from the table
// _MeInitGlyphSubs filled, a pinata tag's icon from its stats. Stage 1 counts the stats unit down and reads its stats
// without testing for none; natively a tag without stats leaves the aid cleared.
void XuiHTMLText___MeGetAidForGlyph(uiXuiHtmlText_s* self, int32_t glyph, uint8_t* aid) {
  const uint32_t code = static_cast<uint32_t>(glyph) & 0xFFFF;
  if (code >= kGlyphFirst && code < kGlyphTagFirst) {
    std::memcpy(aid, Statics()->buttonAids[code - kGlyphFirst], kAidSize);
    return;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(static_cast<int32_t>(code) - 65536 - kTagGlyphBase);
  if (unit == nullptr || unit->common == nullptr) {
    std::memset(aid, 0, kAidSize);
    if (unit != nullptr) {
      --unit->refCount;
    }
    return;
  }
  stats::statsCommonGetIconAid(unit->common, aid);
  --unit->refCount;  // statsManagerClose, inlined
}
DETIP_NATIVE(sub_825BDA78, XuiHTMLText___MeGetAidForGlyph);

// XuiHTMLText::_MeClearTextureCache(this): every glyph of the html given up: a glyph texture no html uses any more is
// released (Retail quirk, kept: the scan of the icon list keeps its old end after a removal and skips the entry moved
// down). The substitutions are emptied; when the html's element is valid it discards its resources, the renderer is
// reset when idle, and unused textures are freed while the font renders nothing.
void XuiHTMLText___MeClearTextureCache(uiXuiHtmlText_s* self) {
  ds::dsList2_s* glyphs = &self->glyphs;
  if (glyphs->top != glyphs->base) {
    uint8_t* const glyphsEnd = glyphs->top;
    for (uint8_t* at = glyphs->base; at < glyphsEnd; at += sizeof(uint16_t)) {
      uint16_t* glyph = reinterpret_cast<uint16_t*>(at);
      ds::dsList2_s* icons = IconList();
      uint8_t* const iconsEnd = icons->top;
      for (uint8_t* iconAt = icons->base; iconAt < iconsEnd; iconAt += sizeof(uiTextIcon_s)) {
        uiTextIcon_s* icon = reinterpret_cast<uiTextIcon_s*>(iconAt);
        const uint32_t iconGlyph = icon->glyph;
        if (iconGlyph != *glyph) {
          continue;
        }
        const uint32_t uses = icon->uses - 1;
        icon->uses = uses;
        if (uses == 0) {
          ReleaseGlyphTexture(icon, iconGlyph);
        }
        *glyph = 0;
      }
    }
    glyphs->listSize = 0;
    glyphs->top = glyphs->base;
  }
  const uiXuiHandle element = self->element;
  if (uiXuiHandleIsValid(element) == 0) {
    return;
  }
  if (element != 0) {
    uiXuiMessage_s msg;
    uint32_t discard[4];
    uiXuiMessageDiscardResources(&msg, discard, kDiscardAll);
    uiXuiBroadcastMessage(element, &msg);
  }
  uiXuiRenderDeviceResetIfIdle();
  if (uiXuiFontRenderIsIdle() != 0) {
    uiXuiFreeUnusedTextures();
    uiXuiFontRenderAttemptRestart();
  }
}
DETIP_NATIVE(sub_825BDB60, XuiHTMLText___MeClearTextureCache);

// XuiHTMLText::_MeInitGlyphSubs(): the html style sheet's wrap prefixes, postfixes and colour tags read, the asset ids
// of the 29 glyph textures looked up, and the icon list made. Stage 1 returns what dsList2ConstructX left in r3, which
// XuiSystemPinata::_MeOnInit passes on through its tail call; natively nothing.
void XuiHTMLText___MeInitGlyphSubs() {
  HtmlTextStatics* statics = Statics();
  uint8_t aid[kAidSize];
  char mangled[256];
  game::gameAssetRefGetAid("htmlstylesheet", aid);
  void* sheet = asset::assetManOpen_821D1CD0(aid);
  for (const StyleString& style : kStyleStrings) {
    char16_t* out = nullptr;
    uint32_t chars = 0;
    if (style.kind == 0) {
      out = statics->wrapPrefixes[style.index];
      chars = kWrapPrefixChars;
    } else if (style.kind == 1) {
      out = statics->wrapPostfixes[style.index];
      chars = kWrapPostfixChars;
    } else {
      out = statics->colourTags[style.index];
      chars = kColourTagChars;
    }
    loc::meMangleTagName("html", style.tag, mangled, static_cast<int32_t>(sizeof(mangled)));
    loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(sheet), mangled, out, chars, 0);
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(sheet));
  for (uint32_t index = 0; index < kButtonGlyphs; ++index) {
    game::gameAssetRefGetAid(kButtonTextureNames[index], statics->buttonAids[index]);
  }
  ds::dsList2ConstructX(&statics->iconList, static_cast<int32_t>(sizeof(uiTextIcon_s)), 4, 0);
  statics->ready = 1;
}
DETIP_NATIVE(sub_825BDDA8, XuiHTMLText___MeInitGlyphSubs);

// Native only: an html text made as the game makes each one (operator new of the 4124 byte object, then the
// constructor), null when out of memory.
uiXuiHtmlText_s* uiXuiHtmlTextCreate() {
  uiXuiHtmlText_s* html = static_cast<uiXuiHtmlText_s*>(gl::glMemAlloc(sizeof(uiXuiHtmlText_s)));
  if (html == nullptr) {
    return nullptr;
  }
  return XuiHTMLText__XuiHTMLText(html);
}

// Native only: an html text deleted (its destructor, then operator delete).
void uiXuiHtmlTextDestroy(uiXuiHtmlText_s* text) {
  if (text == nullptr) {
    return;
  }
  XuiHTMLText__dtor(text);
  gl::glMemFree(text);
}

// Native only: the element an html text shows in (the word at +4116 the game's controls set inline).
void uiXuiHtmlTextSetControl(uiXuiHtmlText_s* html, uiXuiHandle control) {
  html->element = control;
}

// Native only: the same write as the avatar name and the mate mini game's results make it (XuiHTMLText's +4116).
void XuiHTMLTextSetElement(uiXuiHtmlText_s* html, uiXuiHandle element) {
  html->element = element;
}

// Native only: an html text's html (its first field), as the journal's leaderboard menu reads it.
const char16_t* uiXuiHtmlTextGetText(const uiXuiHtmlText_s* html) {
  return html->html;
}

// Native only: the icon list (g_uiTextIconList) and its ready flag.
ds::dsList2_s* uiTextIconListGet() {
  return IconList();
}

uint32_t* uiTextIconListGetReady() {
  return &Statics()->ready;
}

}  // namespace detip::native::ui
