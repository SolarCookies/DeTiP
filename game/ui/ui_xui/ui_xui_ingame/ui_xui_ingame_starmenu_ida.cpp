// ui_xui_ingame_starmenu_ida, native: the star menu's pad selection. Retail 0x8263B500, never decompiled in stage 1
// game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.cpp, so converted straight from the IDB.

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_ida.h"

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_types.h"
#include "game/pad/pad.h"
#include "game/pad/pad_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_mouse.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNone = 0xFFFFFFFFu;

// The scene's state when no transition runs.
constexpr int32_t kSceneIdle = 0;

// The handle on top of the xui system's focus stack, -1 when it is empty.
uint32_t FocusTop(const uiStarMenu_s* self) {
  const ds::dsList_s* stack = self->scene.scene.system->focusManager->focusStack;
  const uint8_t* top = stack->top.get();
  if (top == stack->base.get()) {
    return kNone;
  }
  return *reinterpret_cast<const uint32_t*>(top - stack->blockSize);
}

}  // namespace

// StarMenu::_MeCheckPadSelection(this): while the menu has the focus and nothing was pressed while it was idle, the
// menu pad's main stick (kept as the stick's last direction) mapped to a leaf. A leaf other than none and the selected
// one is selected: with the scene idle the leaf is given the focus with its sound (and the front end's menu presses it
// at once); while a transition runs only the selection pointer is turned to it. Native only: the mouse's pointer picks
// a leaf as the stick would (ui_xui_ingame_starmenu_mouse.h).
void StarMenu___MeCheckPadSelection(uiStarMenu_s* self) {
  if (FocusTop(self) != self->scene.scene.id || self->hadSelection != 0) {
    return;
  }
  pad::padHistory_s* history = &uiStarMenuGetPad()->history;
  ml::mlVec2 stick = history->history[history->currentPage].sticks[0];
  uiStarMenuMousePointStick(self, &stick);
  const uint32_t leaf = StarMenu___MeMapPadStickToLeaf(self, &stick);
  self->stickPrevious = stick;
  if (leaf == kStarMenuNoLeaf || leaf == self->selected) {
    return;
  }
  if (self->scene.scene.state == kSceneIdle) {
    StarMenu___MeGiveLeafFocus(self, leaf, 1, 0);
    if (self->type == kStarMenuFrontend) {
      StarMenu___MeFrontendButtonPressed(self);
    }
    return;
  }
  self->selected = leaf;
  StarMenu___MePointSelectionLeafAtSelectedLeaf(self);
}
DETIP_NATIVE(sub_8263B500, StarMenu___MeCheckPadSelection);

}  // namespace detip::native::ui
