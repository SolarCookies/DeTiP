#pragma once

// support_pinata_crate, native: what the crate file (stage 1 game/support/support_pinata/support_pinata_crate.cpp)
// calls that has no native version yet, or whose native header cannot be included beside the crate's. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native. Declarations other
// pending headers already have are repeated here word for word. Fields the original reads inline from structures with
// no native layout yet are declared as accessors with the offset they stand for.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/support/support_core_types.h"
#include "game/ui/ui_game_alert_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"
#include "platform/platform_win32.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags) (rex_spawn_supportPinataCreateGeneral_
// 82575AB8) and spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, a, b, scale, scale2)
// (rex_spawn_supportPinataCreateGeneralEx_82575C30), which the tools overlay hooks and stage 1 keeps generated. (As in
// bif_pending.h and generator2_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t a, uint32_t b, float scale, float scale2);

}  // namespace detip::native::spawn

namespace detip::native::libcmt {

// strncpy_s (sub_82ADE340) and wcsncpy_s (sub_82ADE758), the CRT's. (As in support_pinata_actor_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes). (As in table_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// The box's live user group (the word at 0x82C4AC74, -1 for none). (As in avatar_pending.h.)
int32_t liveUserGroupGetDefault();

// A local user of the user group (0x82C4AC80 + user * 72): its sign in state (+56; 0 none, 1 signed in, 2 signed in to
// Live; as in scene_pinata_saving_pending.h), its gamertag (+12, 16 wide characters) and its xuid (+48; both as in
// entity_avatar_pinata_crate_pending.h). Read inline.
int32_t liveUserGroupGetUserState(uint32_t user);
const char16_t* liveUserGroupGetUserName(uint32_t user);
uint64_t liveUserGroupGetUserXuid(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::pad {

struct padInfo_s;  // a pad (stage 1 game/pad)

// The user a pad's class reports (its function at +260 called with the pad). Called inline. (As in
// support_pinata_world_pending.h.)
uint32_t padInfoGetUser(padInfo_s* pad);

}  // namespace detip::native::pad

namespace detip::native::cursor {

struct cursorInst_s;

// A cursor's pad (the object at +212, its +8). Read inline. (As in entity_scenecontrol_misc_pending.h.)
pad::padInfo_s* cursorInstGetPad(const cursorInst_s* cursor);

}  // namespace detip::native::cursor

namespace detip::native::ui {

struct uiXuiScene_s;   // an XUI scene object (XuiClass_Scene)
struct uiXuiSystem_s;  // the XUI system the ui draws its scenes with

// The ui system instance's XUI system (MeUiSystemInst +0x28) and its signed in user (+0x2C). Read inline. (As in
// entity_avatar_pinata_store_pending.h and asset_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8) and XuiSystem_c::CreateScene
// (system, id, created, init, a, b). (As in entity_scenecontrol_pinata_frontend_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b);

// XuiClass_Scene__Close(scene) (sub_82293290; as in entity_avatar_pinata_store_pending.h), XuiClass_Scene__NavigateToScene
// (scene, next) (sub_82293158), and an XUI scene's system (+32), own handle (+376) and the object that owns it (+12; the
// last four as in entity_scenecontrol_pinata_competition_pending.h).
void uiXuiSceneClose(uiXuiScene_s* scene);
void uiXuiSceneNavigateToScene(uiXuiScene_s* scene, uint32_t next);
uiXuiSystem_s* uiXuiSceneGetSystem(const uiXuiScene_s* scene);
uint32_t uiXuiSceneGetHandle(const uiXuiScene_s* scene);
void* uiXuiSceneGetOwner(const uiXuiScene_s* scene);

// uiGameAlertSavedInit(kind) (stage 1 game/ui): a saved alert of the kind, glMemAlloc'd.
uiGameAlertSaved_s* uiGameAlertSavedInit(uint32_t kind);

}  // namespace detip::native::ui

namespace detip::native::player {

struct playerInst_s;
struct playerAlerts_s;  // a player's alerts (stage 1 game/player)

// The player workspace (0x83DBED4C): the local player (+4), the tutorial's player (+24), the tutorial flag (+48) and
// the just for fun flag (+52). (As in entity_strategy_pending_id09.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

// A player's level (+20; as in entity_scenecontrol_pinata_store_pending.h) and its alerts (its data at +7792, the
// alerts at that's +32). Read inline.
uint32_t playerInstGetLevel(const playerInst_s* player);
playerAlerts_s* playerInstGetAlerts(playerInst_s* player);

// playerAlertsAddAlert(alerts, alert) (stage 1 game/player): the alert copied onto the player's alerts.
void playerAlertsAddAlert(playerAlerts_s* alerts, const ui::uiGameAlertSaved_s* alert);

}  // namespace detip::native::player

namespace detip::native::stats {

struct statsCommon_s;

}  // namespace detip::native::stats

namespace detip::native::support {

struct supportPinataCrate_s;  // a crate of the crate table (g_pinataCrateTable)

// The crate table (g_pinataCrateTable, 0x83A58FA0, a dsList2_s of 688 byte crates): a crate by index, the table's count
// (its +16) and a crate's in use word (+676). Read inline. (As in entity_avatar_pinata_slotmachine_pending.h.)
supportPinataCrate_s* supportPinataCrateTableGetCrate(int32_t index);
uint32_t supportPinataCrateTableGetCount();
uint32_t supportPinataCrateGetUnlocked(const supportPinataCrate_s* crate);

}  // namespace detip::native::support
