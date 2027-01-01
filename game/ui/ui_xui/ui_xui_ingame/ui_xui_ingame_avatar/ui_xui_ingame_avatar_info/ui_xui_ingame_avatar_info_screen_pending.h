#pragma once

// ui_xui_ingame_avatar_info, native: what the avatar info screen (ui_xui_ingame_avatar_info.cpp) calls that has no
// native version yet, beyond ui_xui_ingame_avatar_info_pending.h (included). Declared only, with the guest symbol each
// stands for; fields of structures with no native layout yet are accessors with the offset the original reads.

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_pending.h"
#include "ml/ml_types.h"

namespace detip::native::model {
struct modelInst_s;  // a model instance (glModel_s)
}  // namespace detip::native::model

namespace detip::native::app {

// The scene's sounds (+0xDB0). (As in scene_access.h, native in game/scene.)
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::avatar {

// The shade of a model (+648 of its glModel: 0 drawn normally, 1 as a silhouette). Written inline. (As in
// ui_xui_ingame_journal_core_pending.h.)
void glModelSetShade(model::modelInst_s* model, float shade);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// The hold the info screen keeps on a cursor's view (the lock word at +3816, cursorLocks_s.unknown_3816) and the
// cursor's hold count (+3832). Read and written inline. (The second as in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t* cursorInstGetInfoViewHeld(cursorInst_s* cursor);
int32_t* cursorInstGetHoldCount(cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::entity {

// XuiControlSetEnable (sub_82368730): native in entity_avatar_pinata_slotmachine_display.cpp, in no header. (As in
// ui_xui_ingame_competition_pending.h.)
int32_t XuiControlSetEnable(uint32_t control, uint32_t enable);

}  // namespace detip::native::entity

namespace detip::native::game {

// What a pip calls when it closes: the context it was given, the result and the result's value (Pip's finished
// callbacks). (As in entity_avatar_pinata_prop_pending.h.)
using gameEventPipCallback = void (*)(void* data, uint32_t a, uint32_t cancelled);

// gameEventSendCharacterFromTablePipCallback(character, line, a, data, b, callback, user, c) (sub_824CB4A0): a
// character's line shown as a pip, the callback called when it closes; returns the pip's handle (as game_event_send.h).
uint32_t gameEventSendCharacterFromTablePipCallback(uint32_t character, uint32_t line, uint32_t a, void* data, uint32_t b, gameEventPipCallback callback, void* user, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::player {

// A player's stage (+28: 1 in the starter stage, 2 the stage a rename needs). Read inline. (As in
// support_pinata_shop_pending.h.)
int32_t playerInstGetStage(const playerInst_s* player);

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiXuiFocusManager_s;

// The ui game's can do sets (g_uiGameCanDoSets, 0x83DC23E8: two of 248 bytes) and the one in use (the word at
// 0x83DC25D8): a set's hold count at `offset`. Read and written inline. (As in cursor_tool_bag_pending.h.)
int32_t uiGameCanDoGetCurrentSet();
int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset);

// The ui system's signed in user (MeUiSystemInst +44, 0x83DBD4EC). Read inline. (As in ui_xui_pinata_pending.h.)
uint32_t uiSystemInstGetUserIndex();

// uiGameAvatarRenameStart(avatar) (sub_825AE978) and uiGameAvatarRenameTick(avatar) (sub_825AEAA0): a rename of the
// avatar started (nonzero when it did), and ticked (nonzero once it is done).
int32_t uiGameAvatarRenameStart(avatar::avatarInst_s* avatar);
int32_t uiGameAvatarRenameTick(avatar::avatarInst_s* avatar);

// uiSystemPinataShowJournalEntryForTag(scene, a, tag, page) (sub_825B6350) and
// uiSystemPinataOpenJournalPageForHyperListUnit(unit, fromId, a) (sub_825B64A8): the journal opened on a tag's entry,
// or on what a hyper list unit links to. (As in the other ui pending headers.)
void uiSystemPinataShowJournalEntryForTag(app::appScene_s* scene, uint32_t a, int32_t tag, uint32_t page);
void uiSystemPinataOpenJournalPageForHyperListUnit(uiXuiHyperListUnit_s* unit, uint32_t fromId, uint32_t a);

// UiSystemPinata::PlayShortDownSfx(scene) (sub_825B6DF8) and XuiSystem_c::meGetSceneWorkspace(system, a)
// (sub_8229A530). (As in ui_xui_ingame_competition_pending.h.)
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene);
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// XuiSystem_c::GetInstance(manager, id) (sub_82297D28): the scene object of an id. (As in
// ui_xui_ingame_competition_pending.h.)
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t handle);

// JournalEntryOptionList::DispatchMessageMap(list, msg) (sub_825BF250): native in the journal conversion
// (ui_xui_ingame_journal_leaderboardmenu.cpp), whose header can not be included beside the UI classes' list types yet.
// The tab list uses it as its message map.
int32_t JournalEntryOptionList__DispatchMessageMap(void* self, uiXuiMessage_s* msg);

// The journal's cursor (ui_xui_ingame_journal.h, whose types header can not be included beside the UI classes' list
// types yet): a new one (operator new, 72 bytes on the guest) and its delete, JournalCursor::JournalCursor (sub_8260B998),
// Tick (sub_8260BB18), SetWanted (sub_8260BD18), and its lit word (+16) and wanted opacity (+64), written inline. (As in
// ui_xui_ingame_competition_pending.h.)
JournalCursor_s* JournalCursor_New();
void JournalCursor_Delete(JournalCursor_s* self);
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);
void JournalCursorSetLitAndOpacity(JournalCursor_s* self, uint32_t lit, float opacity);

}  // namespace detip::native::ui
