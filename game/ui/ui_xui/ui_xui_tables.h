#pragma once

// ui_xui, native: the constant tables of the game's XUI layer (ui_xui_tables.cpp).

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// A package's two names (its +0x00 and +0x14).
struct uiXuiPackageName_s {
  const char* title;
  const char* name;
};

// The scene descriptors by scene id (0x82BDC0C8).
extern const uiXuiSceneDesc_s kXuiSceneDescs[kXuiSceneCount];

// The scene names by scene id (0x82BE9580): "XuiScene_<Common or Pinata>_<name>", the part after the 16 character
// prefix being the scene's own name.
extern const char* const kXuiSceneNames[kXuiSceneCount];
inline constexpr uint32_t kXuiSceneNamePrefix = 16;

// The packages' names by package (0x82BDB0C0).
extern const uiXuiPackageName_s kXuiPackageNames[kXuiPackageCount];

// The skin's descriptor, then the 20 fonts' (0x82BE6988).
extern const uiXuiFontDesc_s kXuiSkinAndFontDescs[1 + kXuiFontCount];

// The descriptor of a scene id. Native only (stage 1 indexes the table inline).
inline const uiXuiSceneDesc_s* uiXuiSceneDescGet(uint32_t sceneId) {
  return &kXuiSceneDescs[sceneId];
}

// The action set names by set (0x82BA1568), "Null" to "MAX".
inline constexpr uint32_t kXuiActionSetCount = 33;
extern const char* const kXuiActionSetNames[kXuiActionSetCount];

inline const char* uiXuiActionSetName(uint32_t set) {
  return kXuiActionSetNames[set];
}

inline const uiXuiFontDesc_s& uiXuiSkinDesc() {
  return kXuiSkinAndFontDescs[0];
}

inline const uiXuiFontDesc_s& uiXuiFontDesc(uint32_t font) {
  return kXuiSkinAndFontDescs[1 + font];
}

}  // namespace detip::native::ui
