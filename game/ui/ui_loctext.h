#pragma once

// ui_loctext, native: the ui's localised texts (stage 1 game/ui/ui_loctext.cpp and its ui_loctext folder): a generic
// item's name, a text by its asset name or its 8 byte id into the shared ui text buffer, the time formats, the
// argument lists a text is filled with, and the pinata texts whose {tag}, {asset}, {text} and {value} names are
// replaced by their arguments. Functions are named after their stage 1 symbols.

#include <cstdint>
#include <string_view>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::ui {

// The kinds of argument (the word at +0 of an argument). ui_loctext_arg_list calls 2 a number and 4 a tag's text;
// the parser (ui_loctext_pinata) reads 1 as an asset id, 2 as a tag, 3 as a text and 4 as a value's text.
inline constexpr int32_t kLocTextArgAsset = 1;
inline constexpr int32_t kLocTextArgTag = 2;
inline constexpr int32_t kLocTextArgText = 3;
inline constexpr int32_t kLocTextArgValue = 4;
inline constexpr uint32_t kLocTextArgKinds = 5;

// An argument (12 bytes, glMemAlloc; a number's is 8): its kind, then its value: a tag (kLocTextArgTag), an 8 byte
// asset id (kLocTextArgAsset), or a text (glMemAlloc, its characters and a 0) and its length in characters.
struct uiLocTextArgText_s {
  Ptr<char16_t> text;  // +0x04
  uint32_t length;     // +0x08
};
struct uiLocTextArg_s {
  int32_t kind;  // +0x00 kLocTextArg*
  union {
    uiLocTextArgText_s text;
    int32_t tag;
    uint8_t aid[8];
  };
};

// An argument list (20 bytes, glMemAlloc): a dsList2_s of Ptr<uiLocTextArg_s>, three blocks at a time.
struct uiLocTextArgList_s {
  ds::dsList2_s list;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiLocTextArg_s) == 12);
static_assert(sizeof(uiLocTextArgList_s) == 20);
#endif

// The cursors meParseLoctextBuffer walks the arguments with: per kind, the index of its next argument, -1 for none.
struct uiLocTextArgCursors_s {
  int32_t at[kLocTextArgKinds];
};

// The shared text buffers the texts are read into, 2048 characters each: the ui's (0x83A55070, uiLocTextGetText and
// the time formats) and the pinata's (g_uiTextBuffer at 0x83E9F4B0, the parsed texts; ui::uiTextBuffer() in
// ui_xui.h). Native only.
inline constexpr uint32_t kLocTextBufferSize = 2048;
char16_t* uiLocTextBuffer();

// ui_loctext.
char16_t* uiLocTextGetGenericItemBuffered(uint32_t item, char16_t* buffer);
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* group, const char* name);
void uiLocTextGetLongFormatTime(const char16_t* firstUnit, float first, float second, const char16_t* secondUnit);
const char16_t* uiLocTextGetFormattedTime(float seconds);

// ui_loctext_arg_list.
uiLocTextArgList_s* uiLocTextArgListInit();
void uiLocTextArgListRelease(uiLocTextArgList_s* list);
void uiLocTextArgListCopy(uiLocTextArgList_s* list, const uiLocTextArgList_s* source);
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag);
void uiLocTextArgListAddNumberArg(uiLocTextArgList_s* list, int32_t value);  // native only: the inlined number argument
void uiLocTextArgListAddTagArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListGetArgAt(const uiLocTextArgList_s* list, uiLocTextArgCursors_s* cursors, int32_t kind);

// ui_loctext_pinata.
const char16_t* uiLocTextPinataGetParsedText(const char* aid, const char* label, const char* tag, uiLocTextArgList_s* args);
// Native only: the next uiLocTextPinataGetParsedText of the asset gives one of the program's own texts (loc_detip.h) in
// place of the asset's, once. For a box of the game's that has to say what the game has no text of.
void uiLocTextPinataSayOnce(std::string_view aid, std::string_view ownKey);
const char16_t* uiLocTextPinataGetPressAButtonText(const uint8_t* locText);
const char16_t* uiLocTextPinataGetParsedTextFromOpenAsset(const void* data, const char* tag, const char* name, uiLocTextArgList_s* args);
void meParseLoctextBuffer(char16_t* text, uiLocTextArgList_s* args);
uint32_t meGetReplacementText(const char16_t* name, char16_t* out, uint32_t size, uiLocTextArgList_s* args, uiLocTextArgCursors_s* cursors);
void meReplaceText(char16_t* start, char16_t* end, const char16_t* replacement, char16_t* text);

}  // namespace detip::native::ui
