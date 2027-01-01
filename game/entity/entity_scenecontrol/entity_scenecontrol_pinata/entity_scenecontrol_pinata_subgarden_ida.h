#pragma once

// entity scenecontrol pinata subgarden (from the IDB), native (stage 2): the sub garden controller's message handler
// (retail 0x8240D358, never decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden.cpp, converted
// straight from the IDB), and what it calls that no header it can include declares.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::live {

// The current session's state (the byte at +4 of the session at 0x82C4A4F4), 100 when there is none. Read inline.
uint8_t liveSessionGetCurrentState();

// liveSessionInstIsHosting(session) (sub_821C2158), liveSessionInstIsActive(session) (sub_82239F10) and
// liveUserGroupGetSessionKey(user, key) (sub_8223EA30), as game/live/live.h declares them (live.h clashes with the
// pinata actor's pending types here), and the user group's users (0x82C4AC80, 72 bytes a user): whether a slot holds
// a user (its first word) and the user's name (+12, 16 wide characters). (As in entity_avatar_pinata_seed_ida.h and
// the crate's pending header.)
uint32_t liveSessionInstIsHosting(uint32_t sessionKey);
int32_t liveSessionInstIsActive(uint32_t sessionKey);
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);
int32_t liveUserGroupIsUserSet(uint32_t user);
const char16_t* liveUserGroupGetUserName(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::support {

// The competition workspace's word at +12 (0x83D1BE14), set while this box has joined a competition (meCompeteJoin,
// supportPinataCompetitionJoin). Read inline. (Native in support_pinata_competition.cpp.)
int32_t supportPinataCompetitionIsRunning();

// supportPinataShop_meClearPlayersList(scene, key) (sub_8259DDC0), supportPinataService_meLeaveService(slot, popScene,
// key) (sub_82596238) and supportPinataServiceLeavingShop(service, key, user) (sub_82596490), as
// game/support/support_pinata_shop.h declares them.
void supportPinataShop_meClearPlayersList(app::appScene_s* scene, uint32_t key);
void supportPinataService_meLeaveService(uint32_t a, uint32_t popScene, uint32_t key);
void supportPinataServiceLeavingShop(uint32_t service, uint32_t key, uint32_t user);

}  // namespace detip::native::support

namespace detip::native::ui {

// The can do sets' current set, uiGameClearCanDoSet(second) (sub_825B06A8) and a set's counter by its byte offset, as
// game/ui/ui_game.h declares them (ui_game.h clashes with live_types.h here).
int32_t& uiGameCanDoSetCurrent();
void uiGameClearCanDoSet(uint32_t second);
int32_t& uiGameCanDoCount(uint32_t set, uint32_t offset);

}  // namespace detip::native::ui

namespace detip::native::traps {

// The traps manager's scene calls (game/traps_manager.cpp, this group's own module).
void trapsManagerReCreateTrapsInScene(app::appScene_s* scene);
void trapsManagerSceneEnded(app::appScene_s* scene);
void trapsManagerAddTrap(avatar::avatarInst_s* avatar);

}  // namespace detip::native::traps

namespace detip::native::entity::scenecontrol {

void entitySceneControlPinataSubGarden_meInstMessage(entitySceneControlPinataSubGardenInst_s* inst, obj::objMsg_s* msg);

}  // namespace detip::native::entity::scenecontrol
