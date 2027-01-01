#pragma once

// ui_xui_ingame_loading, native: the loading scene (Loading, vtbl_Loading 0x82155FC0, scene 138, 476 bytes) and the
// source text answer the loading scenes share (stage 1 ui_xui_ingame_loading.cpp and ui_xui_support_xui2_g3.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// XUIMessageGetSourceData as the loading scenes answer it (XM_GET_SOURCE_TEXT's data): the text, and its flags (+28).
struct uiLoadingBorderSourceText_s {
  int32_t item;
  int32_t index;
  uint32_t isItemData;
  Ptr<const void> text;      // +12
  uint32_t unknown_10[3];
  uint32_t flags;            // +28
};

// The text flags the east Asian languages (8 to 11) get: 0x100 set and 0x400 cleared (stage 1 g3::FlagEastAsianText).
inline void LoadingSourceTextFlagEastAsian(uiLoadingBorderSourceText_s* text, int32_t language) {
  if (language < 8 || language > 11) {
    return;
  }
  text->flags = (text->flags | 0x100u) & ~0x400u;
}

// Loading (476 bytes): the pinata scene and the handle of its hidden unloading button.
struct uiLoading_s {
  uiXuiScenePinata_s scene;
  uiXuiHandle unloadingButton;  // +472
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(uiLoadingBorderSourceText_s, flags) == 28);
static_assert(sizeof(uiLoading_s) == 476);
#endif

}  // namespace detip::native::ui
