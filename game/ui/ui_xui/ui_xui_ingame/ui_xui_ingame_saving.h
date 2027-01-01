#pragma once

// ui_xui_ingame_saving, native: the "saving" message scene (Saving, vtbl_Saving 0x82157FA0, scene 145, 480 bytes),
// shown for at least three seconds while the game saves (stage 1 ui_xui_ingame_saving.cpp).

#include <cstddef>
#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// Saving (480 bytes).
struct uiSaving_s {
  uiXuiScenePinata_s scene;
  uint32_t canClose;  // +472 set once the save is done
  float timeLeft;     // +476 the seconds the message stays up at least
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiSaving_s) == 480 && offsetof(uiSaving_s, timeLeft) == 476);
#endif

int32_t Saving__CreateInstance(uiXuiHandle object, void** out);
uint32_t Saving__OnInit(uiSaving_s* self);
void Saving__OnDestroy(uiSaving_s* self);
void Saving__OnDraw(uiSaving_s* self);

}  // namespace detip::native::ui
