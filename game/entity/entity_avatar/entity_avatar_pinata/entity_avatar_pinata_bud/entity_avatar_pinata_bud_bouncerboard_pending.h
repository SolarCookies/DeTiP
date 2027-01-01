#pragma once

// entity_avatar_pinata_bud_bouncerboard, native: what the bouncer board calls that has no native version yet. Declared
// only, with the guest symbol each stands for. It does not include game/avatar/avatar_pending.h, whose stand ins clash
// with the scene's headers the pinata avatar's declarations come through (entity_avatar_pinata_produce_common.h).

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::model {

struct modelInst_s;  // an avatar's model (glModel_s)

}  // namespace detip::native::model

namespace detip::native::garden {

struct gardenMain_s;

// gardenBudgetSetAvatar(garden, avatar, shown) (sub_824DBA20) and gardenBudgetUnlockSpecies(garden, species, a)
// (sub_824DBBC0): the garden's budget told of the board, and a species unlocked; whether a species is unlocked on the
// board (native in garden_access.h).
void gardenBudgetSetAvatar(gardenMain_s* garden, avatar::avatarInst_s* avatar);
void gardenBudgetUnlockSpecies(gardenMain_s* garden, int32_t species, uint32_t a);
int32_t gardenMainGetSpeciesUnlocked(const gardenMain_s* garden, int32_t species);

}  // namespace detip::native::garden

namespace detip::native::gl {

struct glModelTexOverride_s;

// glModelTexOverrideAlloc(model, name) (sub_822241E0), glModelTexOverrideReplaceTexture(override, texture, frame)
// (sub_82224328) and glModelTexOverrideUpdate(override, time) (sub_82224268). (As in
// entity_avatar_pinata_houseblock_pending.h.)
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name);
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame);
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time);

}  // namespace detip::native::gl

namespace detip::native::player {

// The player workspace's just for fun flag (0x83DBED4C +52), which stage 1 calls the tutorial's. (As in
// entity_avatar_pinata_crate_pending.h.)
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_SetClearPlayerStat(stat, set) (sub_8258ADC8) and supportPinataMsg_Send_JournalEntryUnlock(tag)
// (sub_8258B240), native in support_pinata_msg.h, which cannot sit beside the support avatar headers.
void supportPinataMsg_Send_SetClearPlayerStat(uint32_t stat, uint32_t set);
void supportPinataMsg_Send_JournalEntryUnlock(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::ui {

using uiXuiHandle = uint32_t;  // as ui_xui_pending.h

struct uiBouncerBoard_s;
struct uiXuiClass_s;          // an XUI class
struct uiXuiHandleManager_s;  // an XUI system's handle manager
struct uiXuiSystem_s;         // the XUI system

// The UI system's XUI system and the user it shows to (the pinata net workspace's +40 and +44). (As in
// entity_avatar_pinata_houseblock_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8), an XUI system's handle
// manager (+84) and XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in
// entity_avatar_pinata_houseblock_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uiXuiHandleManager_s* uiXuiSystemGetHandleManager(const uiXuiSystem_s* system);
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiFindClass(name) (sub_826A7A08), XuiObjectFromHandle(handle, object) (sub_826A9758), XuiDynamicCast(handle, class)
// (sub_826AA200) and XuiTextElementSetText(element, text) (sub_82296100). (As in
// entity_scenecontrol_pinata_competition_pending.h and entity_avatar_pinata_houseblock_pending.h.)
uiXuiClass_s* uiXuiFindClass(const char16_t* name);
int32_t uiXuiObjectFromHandle(uint32_t handle, void** object);
uint32_t uiXuiDynamicCast(uint32_t handle, const uiXuiClass_s* xuiClass);
void XuiTextElementSetText(uiXuiHandle* element, const char16_t* text);

// The XUI text class (0x83E9D284). Read inline.
const uiXuiClass_s* uiXuiGetTextClass();

// An XUI text object's text (+32). Read inline.
const char16_t* uiXuiTextGetText(const void* text);

// BouncerBoard::meOpen(board, data) (sub_825E29A8): the scroll scene opened for an executed action.
void BouncerBoard_meOpen(uiBouncerBoard_s* board, uint32_t data);

}  // namespace detip::native::ui
