// ui_loctext_pinata, native: the pinata game's localised texts with their arguments filled in (stage 1 game/ui/
// ui_loctext/ui_loctext_pinata.cpp). A text read into the pinata text buffer (g_uiTextBuffer) is parsed for {tag},
// {asset}, {text} and {value}; each is replaced by the next argument of that kind from the text's argument list: a
// tag's shortest name, an asset id's tail, or a text.

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/loc/loc_detip.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_loctext_pending.h"
#include "game/ui/ui_xui/ui_xui.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kTextLimit = 2048;  // a replacement that would make the text this long is left out

constexpr const char* kLabelText = "text";
constexpr const char* kTagPressAButton = "pressAButtonLabel";

// The argument names a text can hold between braces.
constexpr const char16_t* kNameTag = u"tag";      // a tag (kind 2), by its shortest name
constexpr const char16_t* kNameAsset = u"asset";  // an asset id (kind 1), by its tail
constexpr const char16_t* kNameText = u"text";    // a text (kind 3)
constexpr const char16_t* kNameValue = u"value";  // a text (kind 4)
constexpr const char16_t* kFormatNarrow = u"%hs";

constexpr char16_t kOpenBrace = u'{';
constexpr char16_t kCloseBrace = u'}';
constexpr char16_t kCloseMark = u'>';  // what the closing brace becomes once its replacement was found

constexpr uint32_t kReplacementSize = 1024;
constexpr uint32_t kMangledSize = 256;

// The argument of a kind at its cursor, null when the cursor is at -1 or past the arguments.
const uiLocTextArg_s* ArgumentAt(const uiLocTextArgList_s* args, const uiLocTextArgCursors_s* cursors, int32_t kind) {
  const int32_t index = cursors->at[kind];
  if (index == -1 || static_cast<uint32_t>(index) >= args->list.listSize) {
    return nullptr;
  }
  return *reinterpret_cast<const Ptr<uiLocTextArg_s>*>(args->list.base.get() + args->list.blockSize * static_cast<uint32_t>(index));
}

bool NameIs(const char16_t* name, const char16_t* wanted) {
  return libcmt::wcscoll(name, wanted) == 0;
}

// The own text a loc text asset is to give the next time it is asked for (uiLocTextPinataSayOnce); no asset: none.
struct OwnText {
  std::string asset;
  std::string key;
};

OwnText g_ownText;

// Whether the asset is to give an own text now: it is then in the buffer and forgotten.
bool TakeOwnText(const char* aid, char16_t* buffer, size_t size) {
  if (aid == nullptr || g_ownText.asset.empty() || g_ownText.asset != aid) {
    return false;
  }
  const std::u16string text = loc::locDetipUtf16(loc::locDetipText(std::exchange(g_ownText, {}).key));
  buffer[text.copy(buffer, size - 1)] = 0;
  return true;
}

}  // namespace

// uiLocTextPinataGetParsedText(aid, label, tag, args): the text read into the pinata text buffer and its arguments
// filled in; the buffer, or null when the text was not found.
const char16_t* uiLocTextPinataGetParsedText(const char* aid, const char* label, const char* tag, uiLocTextArgList_s* args) {
  char16_t* buffer = uiTextBuffer();
  if (!TakeOwnText(aid, buffer, kUiTextBufferSize) && loc::locMainGetStringFromTag(aid, label, tag, buffer, kUiTextBufferSize) == 0) {
    return nullptr;
  }
  meParseLoctextBuffer(buffer, args);
  return buffer;
}
DETIP_NATIVE(sub_825B5310, uiLocTextPinataGetParsedText);

void uiLocTextPinataSayOnce(std::string_view aid, std::string_view ownKey) {
  g_ownText = {.asset = std::string(aid), .key = std::string(ownKey)};
}

// uiLocTextPinataGetPressAButtonText(locText): the "press A" label of a loc text by its id, parsed without arguments;
// the buffer either way. Stage 1 sets its own label and tag over the caller's r4 to r7 and hands the lookup a leftover
// r8, so only the id is an argument here.
const char16_t* uiLocTextPinataGetPressAButtonText(const uint8_t* locText) {
  char16_t* buffer = uiTextBuffer();
  if (loc::locMainGetStringFromTagById(locText, kLabelText, kTagPressAButton, buffer, kUiTextBufferSize) != 0) {
    meParseLoctextBuffer(buffer, nullptr);
  }
  return buffer;
}
DETIP_NATIVE(sub_825B53E8, uiLocTextPinataGetPressAButtonText);

// uiLocTextPinataGetParsedTextFromOpenAsset(data, tag, name, args): the text of the mangled tag name read from an open
// loc text asset (its unit's data, as meGetStringFromTagInOpenAsset takes it) into the pinata text buffer and parsed;
// the buffer either way.
const char16_t* uiLocTextPinataGetParsedTextFromOpenAsset(const void* data, const char* tag, const char* name, uiLocTextArgList_s* args) {
  char mangled[kMangledSize];
  loc::meMangleTagName(tag, name, mangled, kMangledSize);
  char16_t* buffer = uiTextBuffer();
  if (loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(data), mangled, buffer, kUiTextBufferSize, 0) != 0) {
    meParseLoctextBuffer(buffer, args);
  }
  return buffer;
}
DETIP_NATIVE(sub_825B5448, uiLocTextPinataGetParsedTextFromOpenAsset);

// meParseLoctextBuffer(text, args): every {name} of the text replaced by its argument. The cursors start at each
// kind's first argument. Stage 1 indexes the cursors by an argument's kind unchecked (the kinds are 1 to 4).
void meParseLoctextBuffer(char16_t* text, uiLocTextArgList_s* args) {
  uiLocTextArgCursors_s cursors;
  char16_t replacement[kReplacementSize];
  if (args != nullptr) {
    const uint32_t count = args->list.listSize;
    for (uint32_t kind = 0; kind < kLocTextArgKinds; ++kind) {
      cursors.at[kind] = -1;
    }
    const uint8_t* element = args->list.base;
    for (uint32_t index = 0; index < count; ++index, element += args->list.blockSize) {
      const uiLocTextArg_s* arg = *reinterpret_cast<const Ptr<uiLocTextArg_s>*>(element);
      int32_t& cursor = cursors.at[arg->kind];
      if (cursor == -1) {
        cursor = static_cast<int32_t>(index);
      }
    }
  }
  char16_t* cursor = text;
  for (;;) {
    char16_t* open = libcmt::wcschr(cursor, kOpenBrace);
    if (open == nullptr) {
      return;
    }
    char16_t* close = libcmt::wcschr(open, kCloseBrace);
    if (close != nullptr) {
      *close = 0;
      if (meGetReplacementText(open + 1, replacement, kReplacementSize, args, &cursors) != 0) {
        *close = kCloseMark;
        meReplaceText(open, close, replacement, text);
      }
    }
    cursor = open + 1;
    if (*cursor == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_825B54B0, meParseLoctextBuffer);

// meGetReplacementText(name, out, size, args, cursors): the text of the next argument of the name's kind into out
// (1024 characters, whatever size says), its cursor moved on; out empty for an unknown name or no such argument.
// Always 1.
uint32_t meGetReplacementText(const char16_t* name, char16_t* out, [[maybe_unused]] uint32_t size, uiLocTextArgList_s* args, uiLocTextArgCursors_s* cursors) {
  if (args != nullptr) {
    if (NameIs(name, kNameTag)) {
      const uiLocTextArg_s* arg = ArgumentAt(args, cursors, kLocTextArgTag);
      if (arg != nullptr) {
        gl::glStringUnicodePrintf(out, kReplacementSize, kFormatNarrow, support::supportPinataTagGetShortestName(arg->tag));
        uiLocTextArgListGetArgAt(args, cursors, kLocTextArgTag);
        return 1;
      }
    } else if (NameIs(name, kNameAsset)) {
      const uiLocTextArg_s* arg = ArgumentAt(args, cursors, kLocTextArgAsset);
      if (arg != nullptr) {
        gl::glStringUnicodePrintf(out, kReplacementSize, kFormatNarrow, asset::assetIdGetTailString(reinterpret_cast<const char*>(arg->aid)));
        uiLocTextArgListGetArgAt(args, cursors, kLocTextArgAsset);
        return 1;
      }
    } else if (NameIs(name, kNameText)) {
      const uiLocTextArg_s* arg = ArgumentAt(args, cursors, kLocTextArgText);
      if (arg != nullptr) {
        libcmt::wcsncpy_s(out, kReplacementSize, arg->text.text, kReplacementSize - 1);
        uiLocTextArgListGetArgAt(args, cursors, kLocTextArgText);
        return 1;
      }
    } else if (NameIs(name, kNameValue)) {
      const uiLocTextArg_s* arg = ArgumentAt(args, cursors, kLocTextArgValue);
      if (arg != nullptr) {
        libcmt::wcsncpy_s(out, kReplacementSize, arg->text.text, kReplacementSize - 1);
        uiLocTextArgListGetArgAt(args, cursors, kLocTextArgValue);
        return 1;
      }
    }
  }
  out[0] = 0;
  return 1;
}
DETIP_NATIVE(sub_825B55C0, meGetReplacementText);

// meReplaceText(start, end, replacement, text): the characters from start to end (both braces) replaced by the
// replacement, the rest of the text moved to fit; nothing when the text would reach 2048 characters.
void meReplaceText(char16_t* start, char16_t* end, const char16_t* replacement, char16_t* text) {
  const int32_t length = xapi::lstrlenW(replacement);
  const int32_t shift = length - static_cast<int32_t>(end - start) - 1;
  const int32_t total = xapi::lstrlenW(text);
  if (!(total + shift < kTextLimit)) {
    return;
  }
  if (shift > 0) {
    // Right, from the terminator down to the character after the closing brace.
    for (char16_t* at = text + total; at != end; --at) {
      at[shift] = *at;
    }
  } else if (shift < 0) {
    // Left, from the character after the closing brace up to and with the terminator.
    char16_t moved = 0;
    char16_t* at = end + 1;
    do {
      moved = *at;
      at[shift] = moved;
      ++at;
    } while (moved != 0);
  }
  const size_t bytes = static_cast<size_t>(length) * sizeof(char16_t);
  if (bytes != 0 && start != replacement) {
    std::memcpy(start, replacement, bytes);
  }
}
DETIP_NATIVE(sub_825B57F0, meReplaceText);

}  // namespace detip::native::ui
