// ui_xui_ingame_slotmachine_cursor, native: SlotMachineCursor (scene 44), the slot machine's cursor over its four reels,
// a JournalCursor the slot machine avatar moves from reel to reel.

#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_slotmachine.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_slotmachine_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneCursor = 44;

constexpr float kOpacityEnabled = 1.0f;   // 0x8215C734
constexpr float kOpacityDisabled = 0.65f;  // 0x82161190
constexpr double kCursorScale = 1.0;      // 0x8215C734

// vtbl_SlotMachineCursor (0x82158798): the pinata scene's table with the cursor's OnInit, OnDestroy, OnTick and its
// enable handler in the key repeat slot (+0x60).
const uiXuiSceneFuncs_s* CursorTable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return SlotMachineCursor__OnInit(SceneAs<uiSlotMachineCursor_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { SlotMachineCursor__OnDestroy(SceneAs<uiSlotMachineCursor_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { SlotMachineCursor__OnTick(SceneAs<uiSlotMachineCursor_s>(scene), seconds); };
    table.onKeyRepeat = +[](uiXuiScene_s* scene, uint32_t enabled) { return SlotMachineCursor__OnSetEnabled(SceneAs<uiSlotMachineCursor_s>(scene), enabled); };
  });
}

}  // namespace

// SlotMachineCursor::CreateInstance(handle, out): a new cursor (scene 44), drawn by hand, its children not found yet.
// kXuiOk, or kXuiOutOfMemory.
int32_t SlotMachineCursor__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiSlotMachineCursor_s>(object, out, kSceneCursor, CursorTable(), [](uiSlotMachineCursor_s* cursor) {
    cursor->cursorElement = 0;
    for (uiXuiHandle& reel : cursor->reels) {
      reel = 0;
    }
    cursor->scene.scene.unknown_160 = 1;
  });
}
DETIP_NATIVE(sub_82633700, SlotMachineCursor__CreateInstance);

// SlotMachineCursor::OnInit(this): never focused; a JournalCursor made over the "cursor" child (null when out of
// memory), the four reels found by name ("Reel_%i" through the shared text buffer), the column cleared and the cursor
// sent at once to the first reel at full size. Returns 1.
uint32_t SlotMachineCursor__OnInit(uiSlotMachineCursor_s* self) {
  self->scene.scene.takesFocus = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"cursor", &self->cursorElement);  // 0x82158774
  void* memory = libcmt::operator_new(static_cast<uint32_t>(sizeof(JournalCursor_s)));
  JournalCursor_s* cursor = nullptr;
  if (memory != nullptr) {
    cursor = JournalCursor__JournalCursor(static_cast<JournalCursor_s*>(memory), self->cursorElement, nullptr);
  }
  self->cursor = cursor;
  char16_t* name = uiTextBuffer();
  name[0] = 0;
  for (uint32_t reel = 0; reel < kSlotMachineReels; ++reel) {
    gl::glStringUnicodePrintf(name, kUiTextBufferSize, u"Reel_%i", reel);  // 0x82158784
    uiXuiElementGetChildById(self->scene.scene.handle, name, &self->reels[reel]);
  }
  self->column = 0;
  // Stage 1 passes a sixth word (1) the guest function never reads.
  JournalCursor__SetWantedOnControl(self->cursor, 1, self->reels[0], 0, 1, kCursorScale);
  return 1;
}
DETIP_NATIVE(sub_82633790, SlotMachineCursor__OnInit);

// SlotMachineCursor::OnDestroy(this): the JournalCursor deleted.
void SlotMachineCursor__OnDestroy(uiSlotMachineCursor_s* self) {
  libcmt::operator_delete(self->cursor);
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_82633870, SlotMachineCursor__OnDestroy);

// SlotMachineCursor::OnTick(this, seconds): the JournalCursor ticks.
void SlotMachineCursor__OnTick(uiSlotMachineCursor_s* self, float seconds) {
  JournalCursor__Tick(self->cursor, seconds);
}
DETIP_NATIVE(sub_826338A8, SlotMachineCursor__OnTick);

// SlotMachineCursor::OnSetEnabled(this, enabled): the cursor lit at full opacity, or dimmed to 0.65. Returns 0.
uint32_t SlotMachineCursor__OnSetEnabled(uiSlotMachineCursor_s* self, uint32_t enabled) {
  JournalCursor_s* cursor = self->cursor;
  cursor->lit = enabled;
  cursor->wantedOpacity = enabled != 0 ? kOpacityEnabled : kOpacityDisabled;
  return 0;
}
DETIP_NATIVE(sub_826338B0, SlotMachineCursor__OnSetEnabled);

// The cursor's fields the slot machine avatar reads inline as it scrolls the cursor (it holds the cursor untyped): its
// JournalCursor (+472), the reel of a column (+480, a word each) and the column it is on (+496).
JournalCursor_s* uiSlotMachineCursorGetJournalCursor(const void* cursor) {
  return static_cast<const uiSlotMachineCursor_s*>(cursor)->cursor;
}

uiXuiHandle uiSlotMachineCursorGetReel(const void* cursor, uint32_t column) {
  return static_cast<const uiSlotMachineCursor_s*>(cursor)->reels[column];
}

uint32_t* uiSlotMachineCursorGetColumn(void* cursor) {
  return &static_cast<uiSlotMachineCursor_s*>(cursor)->column;
}

}  // namespace detip::native::ui
