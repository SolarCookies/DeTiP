#pragma once

// game_live, native: what the game live code calls in other modules that has no native version yet, or that retail
// inlines and no module owns natively yet. Declared only, with the guest symbol or address each stands for; where
// another pending header already declares one, the declaration here is the same.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"

namespace detip::native::live {

struct liveMsg_s;  // a received live message, as the native message handlers of other modules take it
struct liveNetworkAddress_s;

}  // namespace detip::native::live

namespace detip::native::traps {

// The traps manager's inbox handler (sub_825AAEE8, traps_manager.h): the sender's address is its last argument.
int32_t trapsManagerNetHandleMessage(uint32_t unused, const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* from);

}  // namespace detip::native::traps

namespace detip::native::pinataavatar {

// The pinata avatars' owner change handler (sub_82515FF8, pinataavatar.h).
uint32_t pinataavatarHandleOwnerChangeMessage(void* unused, const live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::pinataavatar

namespace detip::native::net {

// The net pack instances gameLiveMainInit sets up inline for the other network modules (their InitDataTable functions,
// which retail inlines there): the guest's pack instance, its constant entries and their count, as stage 1's
// net::InitPackTable rows have them. Native in net_pack_tables.cpp, which keeps the packs and the entries by those
// addresses. No guest symbol.
void netPackInitGuestPackTable(uint32_t instance, uint32_t entries, uint32_t count);

}  // namespace detip::native::net

namespace detip::native::support {

// supportPinataActorInteractionUserLeft(user) (sub_8254FE98). Native in support_pinata_actor.h, declared here as
// defined: that header brings in stand-ins that clash with the live types.
void supportPinataActorInteractionUserLeft(uint32_t user);


}  // namespace detip::native::support

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

// diggablesurfaceSandAndSnowHandleRemoteBrush(msg, offset) (sub_82304D90): a sand and snow brush of another box applied.
void diggablesurfaceSandAndSnowHandleRemoteBrush(const live::liveMsg_s* msg, uint32_t offset);

// The surface's net calls, native in diggablesurface_net.h and declared here as defined: that header clashes with
// avatar_pending.h, which the game live files take in with the avatar net sync.
void diggablesurfaceNetInitDataTable();
uint32_t diggablesurfaceNetUnpack(diggablesurfaceInst_s* surface, const uint8_t* buffer, uint32_t* bit, uint32_t unused, uint32_t* more, ds::dsBitArray_s* receivedRows);
uint32_t diggablesurfaceNetDigFrom(const void* buffer, float* x, float* z, float* radius, float* height, float* depth, uint32_t* mode, uint32_t* smooth, uint32_t* flag);
uint32_t diggablesurfaceNetGrassFrom(const void* buffer, float* x, float* z, float* radius, uint32_t* mode, uint32_t* extra, uint32_t* flag);
void diggableSurfaceNetHandlePlantFieldUpdate(const live::liveMsg_s* msg, uint32_t offset);
uint32_t diggablesurfaceNetHandleMold(const live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::diggablesurface

namespace detip::native::entity {

// entityAvatarPinataCrateNetsyncInitDataTables() (sub_82328E00), entityAvatarPinataFruitNetSyncInitDataTables() (sub_82342048) and entityAvatarPinataFruitDOV2NetSyncInitDataTables()
// (sub_823406A8). Native in the crate and fruit headers, declared here as defined: those headers bring in stand-ins
// that clash with the live types.
void entityAvatarPinataCrateNetsyncInitDataTables();
void entityAvatarPinataFruitNetSyncInitDataTables();
void entityAvatarPinataFruitDOV2NetSyncInitDataTables();

// The toys' list (0x83DBDA94 + 32), which gameLiveMainInit constructs. Native in entity_avatar_pinata_sweet_toy.h,
// declared here as defined for the same reason.
ds::dsList2_s* entityAvatarPinataToyGetToyList();

}  // namespace detip::native::entity

namespace detip::native::pinataactor {

// pinataactorNetSyncInitDataTable() (sub_8250BD88): the pinata actors' net packs set up.
void pinataactorNetSyncInitDataTable();

}  // namespace detip::native::pinataactor

namespace detip::native::game {

// meGameProfileSetStatSaved() (sub_824D91C8): player stat 9382 set (the player was told every rosette is won).
uint32_t meGameProfileSetStatSaved();

// Whether a profile is signed in and loaded (g_gameProfileWorkspace's mode, the word at 0x83A5A820: 14 loaded). Read
// inline.
int32_t gameProfileGetMode();

}  // namespace detip::native::game

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

// The pinatabg's diggable ground (+3712 of the background avatar). Read inline. (As in avatar_pending.h.)
diggablesurface::diggablesurfaceInst_s* avatarInstGetDiggableSurface(const avatarInst_s* background);

}  // namespace detip::native::avatar

namespace detip::native::scene {

// The scene's diggable surface avatar (the word at +1644 points 2400 bytes into it; null when the word is 0). Read
// inline. (As in cursor_inst_pending.h.)
avatar::avatarInst_s* sceneMainGetDiggableSurfaceAvatar(const app::appScene_s* scene);

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiXuiHandleManager_s;

// The bad profile state beside the ui game's hold count (the word at 0x83DC25E4), and the tutorial's freeze (0x83DC25EC)
// and release (0x83DC25F0) after it. Read and written inline. (As in ui_game_pending.h and cursor_camera_pending.h.)
uint32_t* uiGameGetBadProfile();
uint32_t uiTutorialGetFrozen();
uint32_t uiTutorialGetReleased();

// uiGamePlayBackScene(unused, handle) (sub_825B4210) and uiGameOpenLoadingBorder() (sub_825B4B50). Native in
// ui_game.h, declared here as defined: that header brings in ui_game_pending.h, whose stand-ins clash with the live
// types.
void uiGamePlayBackScene(uint32_t unused, uint32_t handle);
void uiGameOpenLoadingBorder();

// XuiHandleManager_c_GetObj(manager, handle) (sub_82297CC8). (As in cursor_inst_tick_pending.h.) XuiSceneInterruptTransitions(object)
// (sub_826B36E0) and XuiDestroyObject(object) (sub_826A9990).
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);
void uiXuiSceneInterruptTransitions(uint32_t object);
void uiXuiDestroyObject(uint32_t object);

}  // namespace detip::native::ui
