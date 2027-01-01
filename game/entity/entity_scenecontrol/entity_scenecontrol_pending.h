#pragma once

// entity scenecontrol, native: what every scene controller file and the shared helpers (entity_scenecontrol_support.h,
// entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h) call that has no native version yet. Declared only,
// with the guest symbol each stands for; they get their definitions when their modules go native.
//
// Fields the original reads inline from structures that have no native layout yet (the entity strategy that the
// entity agents convert, the cursor, the garden) and guest globals other modules own are declared as accessors with the
// offset or address the original uses. Declarations other pending headers already have are repeated word for word.
// Each subfolder's own pending header (entity_scenecontrol_pinata_<group>_pending.h) adds what only its files call.

#include <cstdint>

#include "game/game_event/game_event_netsync.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::actor {

struct actorStrategyInst_s;  // an actor's strategy (game/actor)

}  // namespace detip::native::actor

namespace detip::native::weather {

struct weatherObject_s;  // a scene's weather (game/weather)

}  // namespace detip::native::weather

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor, an object (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (Also in scene_control_pending.h.)
float appGetDeltaTick();

// appSceneGetSceneById(id), inlined: the scene of the scene stack's five units (504 bytes each from +0x90 of the
// workspace at 0x83D26F70: +16 the id, +4 the scene) with that id, null when none has it. (As in generator2_pending.h.)
appScene_s* appSceneGetSceneById(int32_t id);

// The scene's label (sceneName, +0, 128 characters). Read inline.
const char* appSceneGetName(const appScene_s* scene);

// The scene's pinata workspace at +18944 (scene::scenePinata_s, the alias scene_types.h gives it).
scene::sceneMainPinataWorkspace_s* appSceneGetPinata(const appScene_s* scene);

// The scene's weather (+17116). (As in diggablesurface_pending.h.)
weather::weatherObject_s* appSceneGetWeather(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::cursor {

// cursorMainGetCursorDirectingActor(actor) (sub_822CCA18): the cursor directing the actor, null when none does.
cursorInst_s* cursorMainGetCursorDirectingActor(avatar::avatarInst_s* actor);

}  // namespace detip::native::cursor

namespace detip::native::scene {

// The pinata workspace's garden (+2276), defined in scene_pinata_access.cpp; scene_pinata.h declares it too, but that
// header brings in scene_types.h, which clashes with avatar_types.h.
garden::gardenMain_s* scenePinataGetGardenMain(const sceneMainPinataWorkspace_s* pinata);

// sceneAvatarRemoveInstX(avatar) (sub_8225D888), native in scene_avatar.cpp; scene_obj.h declares it too, but that
// header brings in scene_types.h.
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::entity {

struct entityStrategyPinataAnimalInst_s;

// entityStrategyPinataAnimalControllerSet(strategy, controller) (sub_82436E60): the animal's controller (+0x6E4), its
// look at target (+0xA88) cleared, and the ui told (message 661) when this box's cursor directs it. The controllers
// that let an animal go inline it with no controller. (As in entity_strategy_decl_animal.h.)
void entityStrategyPinataAnimalControllerSet(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* controller);

}  // namespace detip::native::entity

namespace detip::native::game {

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440): a character's line said.
// (As in bif_pending.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

}  // namespace detip::native::game

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// avatar_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

// liveUserGroupGetSessionKey(user, sessionKey) (sub_8223EA30). (As in asset_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t sessionKey);

// The signed in user of the ui system (MeUiSystemInst +44, the word at 0x83DBD4EC), and whether a user of the user
// groups (0x82C4AC80, 72 bytes a user) is signed in (its first word nonzero). Read inline.
uint32_t liveUiSystemGetUser();
int32_t liveUserGroupIsSignedIn(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the box key of save's session is a signed in local user.
// (As in actor_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::player {

// The player the pinata code talks to: the tutorial's player while the tutorial or just for fun mode runs and it has
// one, else the local player (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the original.
// (As in pinataactor_body_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// The player workspace at 0x83DBED4C: the local player (+4), the tutorial player (+24), the tutorial flag (+48) and the
// just for fun flag (+52). (As in pinataactor_accessory_pending.h.)
playerInst_s* playerInstGetLocalPlayer();
playerInst_s* playerInstGetTutorialPlayer();
int32_t playerInstGetTutorialFlag();
int32_t playerInstGetJustForFunFlag();

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryAutoPlayerStat(stat, tag, player) (sub_8258ACE8). (As in generator2_pending.h.)
uint32_t supportPinataMsg_Send_QueryAutoPlayerStat(uint32_t stat, int32_t tag, player::playerInst_s* player);

// supportPinataMsg_Send_SetResident(avatar, resident, a) (sub_82588800). (As in generator2_pending.h.)
void supportPinataMsg_Send_SetResident(avatar::avatarInst_s* avatar, uint32_t resident, uint32_t a);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiSystemMessageHandler(msg) (sub_8228E258). (As in scene_control_pending.h.)
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui
