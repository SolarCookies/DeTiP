// ui_loctext_arg_list, native: the argument lists of localised texts (stage 1 game/ui/ui_loctext/ui_loctext_arg/
// ui_loctext_arg_list.cpp): a dsList2_s of argument pointers, an argument being its kind and its value or its text
// (glMemAlloc'd, with its length).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_loctext_pending.h"
#include "game/ui/ui_xui/ui_xui.h"

namespace detip::native::ui {

namespace {

// The kinds as this file names them: 2 a number, 3 a text, 4 a tag's text (the parser's value).
constexpr int32_t kArgNumber = kLocTextArgTag;
constexpr int32_t kArgText = kLocTextArgText;
constexpr int32_t kArgTagText = kLocTextArgValue;

constexpr const char16_t* kTagNameFormat = u"[%hs]";  // 0x8214A200

// A text argument of `kind` added: a new block, a new argument, and a copy of the text (length characters and a 0).
void AddTextArgOfKind(uiLocTextArgList_s* list, const char16_t* text, uint32_t length, int32_t kind) {
  auto* slot = static_cast<Ptr<uiLocTextArg_s>*>(ds::dsList2Insert(&list->list));
  *slot = static_cast<uiLocTextArg_s*>(gl::glMemAlloc(sizeof(uiLocTextArg_s)));
  uiLocTextArg_s* arg = *slot;
  arg->kind = kind;
  auto* copy = static_cast<char16_t*>(gl::glMemAlloc((length + 1) * sizeof(char16_t)));
  arg->text.text = copy;
  libcmt::wcsncpy_s(copy, length + 1, text, length);
  copy[length] = 0;
  arg->text.length = length;
}

}  // namespace

// uiLocTextArgListInit(): a new, empty argument list (glMemAlloc'd), its blocks one argument pointer each, three at a
// time.
uiLocTextArgList_s* uiLocTextArgListInit() {
  auto* list = static_cast<uiLocTextArgList_s*>(gl::glMemAlloc(sizeof(uiLocTextArgList_s)));
  ds::dsList2ConstructX(&list->list, sizeof(Ptr<uiLocTextArg_s>), 3, 0);
  return list;
}
DETIP_NATIVE(sub_825B4F30, uiLocTextArgListInit);

// uiLocTextArgListRelease(list): every argument freed (with its text) from the last one back, as dsList2Remove does it
// inlined, then the list destructed and freed.
void uiLocTextArgListRelease(uiLocTextArgList_s* list) {
  ds::dsList2_s& blocks = list->list;
  while (blocks.top != blocks.base) {
    uint8_t* entry = blocks.top.get() - blocks.blockSize;
    uiLocTextArg_s* arg = *reinterpret_cast<Ptr<uiLocTextArg_s>*>(entry);
    if ((arg->kind == kArgText || arg->kind == kArgTagText) && arg->text.text != nullptr) {
      gl::glMemFree(arg->text.text);
    }
    gl::glMemFree(arg);
    uint8_t* end = blocks.top.get() - blocks.blockSize;
    if (entry < end) {
      std::memmove(entry, entry + blocks.blockSize, static_cast<size_t>(end - entry));
    }
    blocks.top = blocks.top.get() - blocks.blockSize;
    blocks.listSize = static_cast<uint16_t>(blocks.listSize - 1);
  }
  ds::dsList2Destruct(&blocks);
  gl::glMemFree(list);
}
DETIP_NATIVE(sub_825B4F78, uiLocTextArgListRelease);

// uiLocTextArgListCopy(list, source): every argument of source added to list: numbers by an inlined insert, texts and
// tag texts through their add functions. Other kinds are passed over.
void uiLocTextArgListCopy(uiLocTextArgList_s* list, const uiLocTextArgList_s* source) {
  const uint8_t* end = source->list.top;
  for (const uint8_t* block = source->list.base; block < end; block += sizeof(Ptr<uiLocTextArg_s>)) {
    const uiLocTextArg_s* arg = *reinterpret_cast<const Ptr<uiLocTextArg_s>*>(block);
    if (arg->kind == kArgNumber) {
      uiLocTextArgListAddNumberArg(list, arg->tag);
    } else if (arg->kind == kArgText) {
      uiLocTextArgListAddTextArg(list, arg->text.text, arg->text.length);
    } else if (arg->kind == kArgTagText) {
      uiLocTextArgListAddTagArg(list, arg->text.text, arg->text.length);
    }
  }
}
DETIP_NATIVE(sub_825B5050, uiLocTextArgListCopy);

// A number argument added, as its callers inline it (dsList2Insert, then the 8 bytes a number needs; natively the whole
// argument). Native only.
void uiLocTextArgListAddNumberArg(uiLocTextArgList_s* list, int32_t value) {
  auto* slot = static_cast<Ptr<uiLocTextArg_s>*>(ds::dsList2Insert(&list->list));
  *slot = static_cast<uiLocTextArg_s*>(gl::glMemAlloc(sizeof(uiLocTextArg_s)));
  uiLocTextArg_s* arg = *slot;
  arg->kind = kArgNumber;
  arg->tag = value;
}

// uiLocTextArgListAddTextArg(list, text, length): a text argument added. Stage 1 returns nothing; the callers'
// declarations take a word, which none reads: 0.
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length) {
  AddTextArgOfKind(list, text, length, kArgText);
  return 0;
}
DETIP_NATIVE(sub_825B5128, uiLocTextArgListAddTextArg);

// uiLocTextArgListAddTagNameArg(list, tag): the tag's name ("[name]") printed into the shared text buffer and added as
// a text argument, its terminating 0 counted.
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag) {
  char16_t* buffer = uiTextBuffer();
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, kTagNameFormat, support::supportPinataTagName(tag));
  const int32_t length = xapi::lstrlenW(buffer);
  uiLocTextArgListAddTextArg(list, buffer, static_cast<uint32_t>(length + 1));
}
DETIP_NATIVE(sub_825B51A8, uiLocTextArgListAddTagNameArg);

// uiLocTextArgListAddTagArg(list, text, length): a tag text argument added.
void uiLocTextArgListAddTagArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length) {
  AddTextArgOfKind(list, text, length, kArgTagText);
}
DETIP_NATIVE(sub_825B5220, uiLocTextArgListAddTagArg);

// uiLocTextArgListGetArgAt(list, cursors, kind): the kind's cursor (-1 at the end) moved to the next argument of that
// kind after it, or to -1 when there is none.
void uiLocTextArgListGetArgAt(const uiLocTextArgList_s* list, uiLocTextArgCursors_s* cursors, int32_t kind) {
  int32_t& cursor = cursors->at[kind];
  if (cursor == -1) {
    return;
  }
  const uint32_t count = list->list.listSize;
  int32_t found = -1;
  for (uint32_t index = static_cast<uint32_t>(cursor) + 1; index < count; ++index) {
    const uiLocTextArg_s* arg = *reinterpret_cast<const Ptr<uiLocTextArg_s>*>(list->list.base.get() + list->list.blockSize * index);
    if (arg->kind == kind) {
      found = static_cast<int32_t>(index);
      break;
    }
  }
  cursor = found;
}
DETIP_NATIVE(sub_825B52A0, uiLocTextArgListGetArgAt);

}  // namespace detip::native::ui
