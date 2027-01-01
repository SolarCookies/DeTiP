#pragma once

// ui_xui_ingame alerts, native: what the alert classes and the alerts bar share (stage 1 ui_xui_support_xui1.h and
// ui_xui_support_xui2.h, the parts they use): making a class instance, the class's vtable, the shared do nothing slots
// and the alert's timelines.

#include <cstdint>

#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"
#include "game/ui/ui_xui/ui_xui_pending.h"

namespace detip::native::ui {

// The vtable of an alert, its own slots after the scene's.
inline const IngameAlertFuncs_s* AlertFuncs(const IngameAlert_s* alert) {
  return reinterpret_cast<const IngameAlertFuncs_s*>(alert->base.scene.vtable.get());
}

// A class's vtable as the scene field holds it.
inline const uiXuiSceneFuncs_s* SceneFuncsOf(const IngameAlertFuncs_s* funcs) {
  return &funcs->scene;
}

// The shared slot functions of the guest's tables: nullsub_1 (nothing), ReturnOne (1) and rex_Null (0).
inline void AlertSlotNothing([[maybe_unused]] IngameAlert_s* self) {}
inline void AlertSlotNothingTick([[maybe_unused]] IngameAlert_s* self, [[maybe_unused]] float seconds) {}
inline uint32_t AlertSlotZero([[maybe_unused]] IngameAlert_s* self) {
  return 0;
}
inline uint32_t AlertSlotZeroWord([[maybe_unused]] IngameAlert_s* self, [[maybe_unused]] uint32_t value) {
  return 0;
}
inline uint32_t AlertSlotOne([[maybe_unused]] IngameAlert_s* self) {
  return 1;
}
inline uint32_t AlertSlotOneWord([[maybe_unused]] IngameAlert_s* self, [[maybe_unused]] uint32_t value) {
  return 1;
}
inline uint32_t AlertSlotOneEnable([[maybe_unused]] IngameAlert_s* self, [[maybe_unused]] uint32_t enable) {
  return 1;
}
inline uiGameAlertSaved_s* AlertSlotNoSave([[maybe_unused]] IngameAlert_s* self) {
  return nullptr;
}
inline uint32_t AlertSlotNoSubject([[maybe_unused]] IngameAlert_s* self, [[maybe_unused]] char* key, [[maybe_unused]] uiLocTextArgList_s* args, [[maybe_unused]] const char** group, [[maybe_unused]] const char** tag) {
  return 0;
}
inline const award::awardId_s* AlertSlotNoName([[maybe_unused]] IngameAlert_s* self) {
  return nullptr;
}

// The XUI timeline of the alert's element played from `start` to `end` (XuiControlPlayVisualRangeEx with no initial
// frame; its last argument, 1, has no counterpart in the UI's call).
inline int32_t PlayAlertTimeline(IngameAlert_s* self, const char16_t* start, const char16_t* end) {
  return uiXuiControlPlayVisualRange(self->base.scene.handle, start, nullptr, end);
}

// A cursor of a garden scene's ui game block (slot 0 its +20, slot 1 its +24, of the pinata workspace's +2280). The
// original adds 2280 to the pinata workspace's address and tests the sum, which only fails for a workspace at -2280;
// natively a scene without a pinata workspace has no cursor.
inline cursor::cursorInst_s* GardenCursor(app::appScene_s* scene, uint32_t slot) {
  if (scene == nullptr) {
    return nullptr;
  }
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  return pinata != nullptr ? scene::scenePinataGetUiGameCursor(pinata, slot) : nullptr;
}

// The IngameAlert (or other class instance) a scene is, for the slots of the scene's vtable: every instance starts with
// its scene.
template <typename T = IngameAlert_s>
T* AlertOf(uiXuiScene_s* scene) {
  return reinterpret_cast<T*>(scene);
}

}  // namespace detip::native::ui
