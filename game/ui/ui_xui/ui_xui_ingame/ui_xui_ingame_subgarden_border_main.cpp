// ui_xui_ingame_subgarden_border_main, native: SubGardenBorderMain, the border scene that brings the player back from
// a sub garden to the main garden, and the init the arctic, desert and main borders share.

#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneMain = 117;
constexpr uint32_t kActivitySubGarden = 17;

}  // namespace

// The arctic, desert and main borders' init (IDA names it after the desert, the PDB puts it in this file)(this, init):
// the sub garden border's. Returns 1.
uint32_t SubGardenBorderMain__OnInit(uiSubGardenBorder_s* self, const uiSubGardenBorderInit_s* init) {
  SubGardenBorder__OnInit(self, init);
  return 1;
}
DETIP_NATIVE(sub_8263F950, SubGardenBorderMain__OnInit);

// SubGardenBorderMain::CreateInstance(handle, out): a new 600 byte sub garden border of scene 117. kXuiOk, or
// kXuiOutOfMemory.
int32_t SubGardenBorderMain__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiSubGardenBorder_s>(object, out, kSceneMain, SubGardenBorderMain_GetVtable());
}
DETIP_NATIVE(sub_8263F9F0, SubGardenBorderMain__CreateInstance);

// SubGardenBorderMain::OnDestroy(this): the targets of the active scene's main cursor ticked once as if they always
// refill (their +0x54 set for the tick) when the targets' cursor is in a scene, then the sub garden activity ended, no
// sub garden border open any more and the border's.
void SubGardenBorderMain__OnDestroy(uiSubGardenBorder_s* self) {
  cursor::cursorInst_s* cursor = BorderSceneCursor(BorderActiveScene(), 0);
  // Retail quirk: without a cursor the original reads +220 of guest address 0; natively the tick is skipped.
  cursor::cursorTarget_s* targets = cursor != nullptr ? cursor->target.get() : nullptr;
  if (targets != nullptr && targets->cursor->base.scene != nullptr) {
    const int32_t saved = targets->alwaysRefill;
    targets->alwaysRefill = 1;
    cursor::cursorTargetTick(targets);
    targets->alwaysRefill = saved;
  }
  support::supportPinataMsg_Send_SetPlayerActivity(kActivitySubGarden, 0);
  SubGardenBorderOpen() = nullptr;
  Border__OnDestroy(&self->border);
}
DETIP_NATIVE(sub_8263FA68, SubGardenBorderMain__OnDestroy);

}  // namespace detip::native::ui
