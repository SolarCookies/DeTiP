#pragma once

// ui_xui_ingame alert classes, native: what the award, character, fight, first sighting and mail alerts (stage 1
// ui_xui_ingame_alert/ui_xui_ingame_alert_award.cpp, _character.cpp, _fight.cpp, _firstsighting.cpp and _mail.cpp) call
// that has no native version yet, beyond what ui_xui_ingame_journal_alerts_pending.h already declares. Declared only,
// with the guest symbol each stands for.
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet. They are accessors, with the address or offset the original reads. A few structs are stand ins for
// blocks of modules not native yet, with only the fields these alerts reach.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_game_alert_types.h"
#include "game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_pending.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "platform/platform_win32.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cursor {
struct cursorMarker_s;
}  // namespace detip::native::cursor

namespace detip::native::ds {
struct dsList2_s;
}  // namespace detip::native::ds

namespace detip::native::stats {
struct statsCommon_s;
}  // namespace detip::native::stats

namespace detip::native::support {
struct supportPinataCrate_s;
}  // namespace detip::native::support

namespace detip::native::ui {

struct IngameAlertMail_s;

// ---------------------------------------------------------------------------------------------------------------------
// The remote camera scenes' init data (stage 1 ui_xui_ingame_remotecamera.cpp, the ingame group's)
// ---------------------------------------------------------------------------------------------------------------------

// The init data of the fight camera (scene 34): the remote camera's block (uiRemoteCameraInit_s, whose first 24 bytes
// it repeats) with two avatars to look at and a word after them.
struct uiRemoteCameraPairInit_s {
  Fn<uiRemoteCameraFinishedFunc> finished;  // +0x00
  Ptr<IngameAlert_s> alert;                 // +0x04
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t canLeave;                        // +0x10
  uint32_t closes;                          // +0x14
  Ptr<avatar::avatarInst_s> target;         // +0x18
  Ptr<avatar::avatarInst_s> second;         // +0x1C
  uint32_t unknown_20;                      // +0x20 cleared
};

// The init data of the first sighting intro (scene 33): the remote camera's block with the scene the animal is in,
// the intro's bundle, its audio cue, a scale (1), a word (1), the species' name, whether the species is unlocked and
// the species.
struct uiRemoteCameraIntroInit_s {
  Fn<uiRemoteCameraFinishedFunc> finished;  // +0x00
  Ptr<IngameAlert_s> alert;                 // +0x04
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t canLeave;                        // +0x10
  uint32_t closes;                          // +0x14
  Ptr<app::appScene_s> scene;               // +0x18
  Ptr<const uint8_t> bundle;                // +0x1C the cutscene bundle's 8 byte aid
  Ptr<const char> cue;                      // +0x20
  float scale;                              // +0x24
  uint32_t unknown_28;                      // +0x28 1
  Ptr<const char16_t> name;                 // +0x2C
  int32_t unlocked;                         // +0x30
  int32_t species;                          // +0x34
};

static_assert(offsetof(uiRemoteCameraPairInit_s, alert) == offsetof(uiRemoteCameraInit_s, alert) && offsetof(uiRemoteCameraPairInit_s, canLeave) == offsetof(uiRemoteCameraInit_s, canLeave) && offsetof(uiRemoteCameraPairInit_s, target) == offsetof(uiRemoteCameraInit_s, target));
static_assert(offsetof(uiRemoteCameraIntroInit_s, alert) == offsetof(uiRemoteCameraInit_s, alert) && offsetof(uiRemoteCameraIntroInit_s, closes) == offsetof(uiRemoteCameraInit_s, closes) && offsetof(uiRemoteCameraIntroInit_s, scene) == offsetof(uiRemoteCameraInit_s, target));

// IngameRemoteCamera (scene 32, stage 1 ui_xui_ingame_remotecamera.cpp, the ingame group's): a stand in with the field
// the character alert reads, whether the camera may be left (+484).
struct IngameRemoteCamera_s {
  uiXuiScenePinata_s base;  // +0x000
  uint8_t unknown_1D8[12];
  uint32_t canLeave;        // +0x1E4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiRemoteCameraPairInit_s) == 36 && sizeof(uiRemoteCameraIntroInit_s) == 56);
static_assert(offsetof(IngameRemoteCamera_s, canLeave) == 484);
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The localised text arguments (stage 1 game/ui/ui_loctext)
// ---------------------------------------------------------------------------------------------------------------------

// A number argument of an argument list (8 bytes: its type, 2, and its value). An argument list is a dsList2_s of
// argument pointers (4 byte blocks on the guest); the first sighting alert adds a number argument inline.
inline constexpr int32_t kLocTextArgNumber = 2;
struct uiLocTextArgNumber_s {
  int32_t type;
  int32_t value;
};

// uiLocTextGetTextById(locText, group, name) (sub_8228DA40). (As in entity_scenecontrol_pinata_slotmachine_pending.h.)
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* group, const char* name);
// meParseLoctextBuffer(text, args) (sub_825B54B0): a localised text's argument tokens parsed into the arguments.
void meParseLoctextBuffer(char16_t* text, uiLocTextArgList_s* args);

// ---------------------------------------------------------------------------------------------------------------------
// The pip data (stage 1 ui_xui_ds_pip.cpp, the UI classes group's)
// ---------------------------------------------------------------------------------------------------------------------

// The pip asset and the pip data (uiPipAsset_s, uiXuiDsPip_s) are ui_xui_ds/ui_xui_ds_pip_types.h's.

// uiXuiDsPipInit(aid) (sub_825C6038), uiXuiDsPipRelease(pip) (sub_825C6118), uiXuiDsPipGetFirstText(pip, group, name,
// args) (sub_825C62D0) and uiXuiDsPipGetFirstTextId(out, pip) (sub_825C6178).
uiXuiDsPip_s* uiXuiDsPipInit(const uint8_t* aid);
void uiXuiDsPipRelease(uiXuiDsPip_s* pip);
const char16_t* uiXuiDsPipGetFirstText(uiXuiDsPip_s* pip, const char* group, const char* name, uiLocTextArgList_s* args);
int32_t uiXuiDsPipGetFirstTextId(char* out, uiXuiDsPip_s* pip);

// ---------------------------------------------------------------------------------------------------------------------
// The XUI system, the ui system and the ui game (stage 1 ui_xui_system.cpp, ui_system, ui_game)
// ---------------------------------------------------------------------------------------------------------------------

// uiSetText(handle, text) (sub_82294B28). (As in ui_xui_ingame_history_pending.h.)
int32_t uiSetText(uiXuiHandle handle, const char16_t* text);
// uiXuiSystemControlSetTexture_Obj(control, texture) (sub_82298680). (As in ui_xui_ingame_competition_pending.h.)
int32_t uiXuiSystemControlSetTexture_Obj(uiXuiHandle control, const void* texture);
// uiSystemMessageHandler(msg) (sub_8228E258). (As in award_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

// uiGameGetImageFromTag(tag, image) (sub_825B4698): the image aid of a tag. (As in entity_avatar_pinata_bag_pending.h.)
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image);
// uiGameGetFirstSightingCutscene(tag, cutscene) (sub_825B4A60): the first sighting cutscene's bundle aid of a species,
// nonzero when it has one. (As in ui_xui_ingame_journal_core_pending.h.)
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene);

// Fields of the ui system instance (MeUiSystemInst, 0x83DBD4C0), read and written inline: the attract sequence's two
// video name lists (+24824 and +24828, dsList2_s pointers its front end class unregistration destroys), the mail alert
// the post office has open (+24852) and the produce ready pip's aid (+24856, 8 bytes, looked up once).
Ptr<ds::dsList2_s>* uiSystemInstGetAttractVideoList(uint32_t index);
Ptr<IngameAlertMail_s>* uiSystemInstGetOpenMailAlert();
uint8_t* uiSystemInstGetProduceReadyAid();

// The ui states (MeUiSystemInst + 20264 at 0x83DC23E8, 248 bytes each): the index of the current one (the word at
// +496), and a word of a state by its index. Read and written inline.
int32_t uiStateGetCurrentIndex();
uint32_t* uiStateGetWordAt(uint32_t index, uint32_t offset);

}  // namespace detip::native::ui

namespace detip::native::avatar {

// avatarPosGet(avatar, pos) (sub_821EBC08). (As in actor_body_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::cursor {

// cursorMarkerGetActiveToken(marker) (sub_822DF958): the wedge avatar the marker holds active. (As in cursor_pending.h.)
avatar::avatarInst_s* cursorMarkerGetActiveToken(cursorMarker_s* marker);
// The placed counts (+332, +340) cleared (cursorMarkerResetPlacedCount, inlined). (As in cursor_tool_bag_pending.h.)
void cursorMarkerResetPlacedCount(cursorMarker_s* marker);

}  // namespace detip::native::cursor

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);
// gameAssetRefGetAidString(label, aidText) (sub_822214B0). (As in audio_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);
// gameDigitalObjectsHasUnhandled() (sub_824C8C70): nonzero while a digital object waits to be handled.
uint32_t gameDigitalObjectsHasUnhandled();

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
// liveUserGroupGetSessionKey(user, key) (sub_8223EA30). (As in entity_scenecontrol_pinata_competition_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);
// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16). (As in
// entity_avatar_pinata_home_pending.h.)
uint32_t liveUserGroupGetMember(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38) and pinataobjGetLocNameOfStats(stats) (sub_82523B88). (As in
// entity_avatar_pinata_bag_pending.h and ui_xui_class_pinata_lists_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);
const char16_t* pinataobjGetLocNameOfStats(const stats::statsCommon_s* stats);

}  // namespace detip::native::pinataobj

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8). (As in cursor_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

// The crate table (g_pinataCrateTable, 0x83A58FA0, a dsList2_s of 688 byte digital objects): an object by index and
// the table's count (its +16). (As in support_pinata_crate_pending.h.) An object's data (its +4), the crate a mail alert
// keeps. Read inline.
supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index);
uint32_t supportPinataCrateTableGetCount();
void* supportPinataCrateGetData(const supportPinataCrate_s* crate);

}  // namespace detip::native::support
