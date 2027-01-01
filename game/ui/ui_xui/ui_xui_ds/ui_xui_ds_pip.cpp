// ui_xui_ds_pip, native: the pip data the ui loads for a character: its bundles, its open pip asset and its id, and the
// id of its first text.
//
// Stage 1 reads the asset's records raw; natively the asset is the record ui_xui_ds_pip_types.h describes
// (uiPipAsset_s), which the pip loader fills from the installed json, and the pip's cursor is an index into its items.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_system_pending.h"

namespace detip::native::ui {

namespace {

constexpr const char* kGroupCharacter = "character";  // 0x8214CE5C
constexpr const char* kWildcard = "*";                // 0x8211360C

// strlen, as the original inlines it.
uint32_t Length(const char* text) {
  uint32_t length = 0;
  while (text[length] != 0) {
    ++length;
  }
  return length;
}

}  // namespace

// uiXuiDsPipInit(aid): a new pip for the asset: its bundles loaded, its unit opened when they already are (else marked
// pending), and the id kept. Returns the pip. (The allocation is not checked, as in the original.)
uiXuiDsPip_s* uiXuiDsPipInit(const uint8_t* aid) {
  uiXuiDsPip_s* pip = static_cast<uiXuiDsPip_s*>(gl::glMemAlloc(sizeof(uiXuiDsPip_s)));
  gl::glMemGetAllocSize(pip);
  asset::assetDbPackageManagerLoadBundlesX(aid, &pip->load, 0, 0);
  if (asset::assetDbPackageManagerIsUnitLoaded(&pip->load) != 0) {
    pip->pending = 0;
    pip->data = static_cast<const uiPipAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  } else {
    pip->data = nullptr;
    pip->pending = 1;
  }
  pip->next = 0;
  if (pip->id != aid) {
    std::memcpy(pip->id, aid, sizeof(pip->id));
  }
  return pip;
}
DETIP_NATIVE(sub_825C6038, uiXuiDsPipInit);

// uiXuiDsPipRelease(pip): its unit closed, its bundles freed and the pip freed.
void uiXuiDsPipRelease(uiXuiDsPip_s* pip) {
  const uiPipAsset_s* data = pip->data;
  if (data != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(data));
    pip->data = nullptr;
    pip->next = 0;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&pip->load);
  gl::glMemFree(pip);
}
DETIP_NATIVE(sub_825C6118, uiXuiDsPipRelease);

// uiXuiDsPipGetFirstText(pip, group, name, args): the character text `name` of the pip's first text, null without one.
// The group is not read: the text is always looked up in "character".
const char16_t* uiXuiDsPipGetFirstText(uiXuiDsPip_s* pip, [[maybe_unused]] const char* group, const char* name, uiLocTextArgList_s* args) {
  char aid[kPipAidSize];
  if (uiXuiDsPipGetFirstTextId(aid, pip) == 0) {
    return nullptr;
  }
  return uiLocTextPinataGetParsedText(aid, kGroupCharacter, name, args);
}
DETIP_NATIVE(sub_825C62D0, uiXuiDsPipGetFirstText);

// uiXuiDsPipGetFirstTextId(out, pip): the loc text of the pip's first text, choice or money item into out (128
// characters); a text item with its wildcard set has its aid's tail replaced by "*". 1, 0 without such an item (or while
// the pip's bundles load).
int32_t uiXuiDsPipGetFirstTextId(char* out, uiXuiDsPip_s* pip) {
  if (pip->data == nullptr) {
    return 0;
  }
  for (const uiPipItem_s& item : pip->data->items) {
    if (item.type == kPipItemEnd) {
      return 0;
    }
    if (item.type == kPipItemChoice || item.type == kPipItemMoney || (item.type == kPipItemText && item.text.wildcard == 0)) {
      const char* loc = item.type == kPipItemChoice ? item.choice.loc : item.type == kPipItemMoney ? item.money.loc : item.text.loc;
      libcmt::strncpy_s(out, kPipAidSize, loc, kPipAidSize - 1);
      return 1;
    }
    if (item.type == kPipItemText) {
      char aid[kPipAidSize];
      aid[0] = 0;
      std::memset(aid + 1, 0, kPipAidSize - 1);
      libcmt::strncpy_s(aid, kPipAidSize, item.text.loc, kPipAidSize - 1);
      const uint32_t length = Length(aid);
      const uint32_t tailLength = Length(asset::assetIdGetTailString(item.text.loc));
      libcmt::strncpy_s(aid + (length - tailLength), 2, kWildcard, 1);
      libcmt::strncpy_s(out, kPipAidSize, aid, kPipAidSize - 1);
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825C6178, uiXuiDsPipGetFirstTextId);

}  // namespace detip::native::ui
