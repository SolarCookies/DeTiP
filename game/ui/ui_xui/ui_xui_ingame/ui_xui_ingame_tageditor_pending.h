#pragma once

// ui_xui_ingame_tageditor, native: what the tag editor calls that has no native version yet, or that is native in a
// header that can not be included here. Declared only, with the guest symbol each stands for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::support {
struct supportPinataLabelRect_s;
}  // namespace detip::native::support

namespace detip::native::entity {

// XuiControlSetEnable (sub_82368730): native in entity_avatar_pinata_slotmachine_display.cpp, declared in
// entity_avatar_pinata_slotmachine.h. (As in ui_xui_ingame_competition_pending.h.)
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line from its
// table said; the event's id. (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// atol(text) (sub_82ADE670): the guest CRT's. (As in pinatajuice_pending.h.)
int32_t atol(const char* text);

}  // namespace detip::native::libcmt

namespace detip::native::ui {

struct JournalCursor_s;  // a journal cursor (ui_xui_ingame_journal_types.h, which can not be included beside the lists)
struct uiTagEditorMainMenu_s;

// JournalCursor (ui_xui_ingame_journal.h): a new one (operator new of its size) and its constructor (sub_8260B998),
// Tick (sub_8260BB18) and SetWanted (sub_8260BD18). (As in ui_xui_ingame_competition_pending.h.)
JournalCursor_s* JournalCursor_New();
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);

// The offscreen drawing the bars are made with: uiOffscreenBegin(rect) (sub_82204E50) and uiOffscreenResolve(header)
// (sub_82205068). (As in support_pinata_label_pending.h.)
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect);
void uiOffscreenResolve(render::TextureRef header);

// JournalCursor's delete (operator delete of the cursor; ui_xui_ingame_journal_entry.cpp). (As in
// ui_xui_ingame_competition_pending.h.)
void JournalCursor_Delete(JournalCursor_s* self);

}  // namespace detip::native::ui
