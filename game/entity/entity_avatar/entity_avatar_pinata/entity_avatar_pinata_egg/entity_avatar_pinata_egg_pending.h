#pragma once

// entity_avatar_pinata_egg, native: what the egg's files call that has no native version yet. Declared only, with the
// guest symbol each stands for. What the house block calls too is declared once, in the house block's pending header,
// which this one includes; the rest follows, repeated word for word where another pending header has it (named). Like
// the house block's, it does not include game/avatar/avatar_pending.h or entity_avatar_pending.h.
//
// Fields the original reads inline from structures of modules that are not native are declared as accessors with the
// offset they stand for.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_pending.h"
#include "game/game_event/game_event_netsync.h"
#include "game/net/net_pack.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::anim {

struct animPose_s;

}  // namespace detip::native::anim

namespace detip::native::game {

struct gameIdPatchupTask_s;  // a task that finds an object again by its game id once it exists

}  // namespace detip::native::game

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::ui {

struct uiLocTextArgList_s;  // the arguments a localised text is filled with

}  // namespace detip::native::ui

namespace detip::native::app {

// The scene a scene slot in the state holds (the five app scene units, their type read as a state), null when none
// is; the garden scene is in state 1. Inlined by the original. (As in avatar_pending.h.)
appScene_s* appSceneGetSceneInState(int32_t state);

}  // namespace detip::native::app

namespace detip::native::db {

// A model asset's bounds (its runtime +28), their radius at +36: the radius, null when the model has no bounds. Read
// inline. (As in entity_avatar_pinata_bifplant_pending.h.)
const float* dbModelGetBoundsRadius(const dbModel_s* model);

}  // namespace detip::native::db

namespace detip::native::entity {

// The egg's dino and dragon data serialisers (stage 1 keeps them in entity_avatar_pinata_fence_donetsync.cpp):
// entityAvatarPinataEggDino_Serialise(stream, dino) (sub_823383E0, as in entity_scenecontrol_pinata_store_pending.h)
// and entityAvatarPinataEggDragon_Serialise(stream, dragon) (sub_82338560). (As the fence's
// entity_avatar_pinata_fence.h declares them.)
int32_t entityAvatarPinataEggDino_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDino_s* dino);
int32_t entityAvatarPinataEggDragon_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataEggDragon_s* dragon);

// The home's fields the egg clears when it leaves its home (the home's entityAvatarPinataHomeInst_s, another class):
// whether its mating room is busy (+3832) and whether its egg position is in use (+3836). Written inline.
uint32_t* entityAvatarPinataHomeGetMatingRoomBusy(avatar::avatarInst_s* home);
uint32_t* entityAvatarPinataHomeGetEggPositionUsed(avatar::avatarInst_s* home);

}  // namespace detip::native::entity

namespace detip::native::game {

// What gameIdPatchupAddTask calls once the object of an id exists: (avatar, id, userData). (As in bif_pending.h.)
using gameIdPatchupCallback = void (*)(avatar::avatarInst_s* avatar, const obj::gameIdComplete_s* id, void* userData);

// gameIdPatchupAddTask(id, slot, callback, userData) (sub_82221B28): a task that fills slot with the object of id once
// it exists, and calls callback. (As in bif_pending.h.)
gameIdPatchupTask_s* gameIdPatchupAddTask(const obj::gameIdComplete_s* id, Ptr<avatar::avatarInst_s>* slot, gameIdPatchupCallback callback, void* userData);

// gameIdFindOwner(id, a, b) (sub_82221FE8): the object of a game id, null when there is none. (As in avatar_pending.h.)
avatar::avatarInst_s* gameIdFindOwner(const obj::gameIdComplete_s* id, uint32_t a, uint32_t b);

// gameEventSendCharacterFromTable(character, line, avatar, allsObj, subject, c) (sub_824CB440). (As in
// entity_avatar_pinata_bifplant_pending.h.) gameEventNetSyncSendCharacterEvent(player, character, line, avatar,
// allsObj, subject) (sub_824C9B38). (As in entity_strategy_pending_id03.h.)
uint32_t gameEventSendCharacterFromTable(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, avatar::avatarInst_s* allsObj, avatar::avatarInst_s* subject, uint32_t c);

// gameEventSendCharacterFromTableArgList(character, line, avatar, ingame, subject, args, keepOpen) (sub_824CB508): a
// character's line with its text arguments; the alert it raised. (As in game_event_send.h.)
uint32_t gameEventSendCharacterFromTableArgList(uint32_t character, uint32_t line, avatar::avatarInst_s* avatar, void* ingame, void* subject, ui::uiLocTextArgList_s* args, uint32_t keepOpen);

}  // namespace detip::native::game

namespace detip::native::garden {

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero when the garden budget takes one more of tag. (As
// in bif_pending.h.) gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's
// class while it is set. (As in entity_avatar_pinata_bifplant_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

// gardenPavingIsPavingPresentAtPos(garden, pos) (sub_824E3C70): the paving at the position, null for none. (The
// gardenparts scene control's pending header declares it returning a word; the egg reads the paving's tag from the
// answer, so it is an avatar.)
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos);

}  // namespace detip::native::garden

namespace detip::native::gl {

// glModelGetPose(model) (sub_82225890): the pose of the active scene's buffer, its override when set. (As in
// avatar_pending.h.) glModelReleaseTextureOverides(model) (sub_82226478). (As in support_pinata_garden_pending.h.)
anim::animPose_s* glModelGetPose(model::modelInst_s* model);
void glModelReleaseTextureOverides(model::modelInst_s* model);

}  // namespace detip::native::gl

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8): 0xFFFFFFFF when the object is this box's. (As in avatar_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::platform::online {

// netPackDOV1PinataCompressBoolTo(buffer, flag, extraOffset) (sub_824F9308) and netPackDOV1PinataCompressBoolFrom(buffer,
// flag, extraOffset) (sub_824F9368): a flag as one bit written or read (1 or 0); the bits taken.
uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, uint32_t flag, uint32_t extraOffset);

// The egg's pack instances (built by the pinata net code before it): version 1's create (0x83DBD7C0), version 2's
// (0x83DBD7D0) and the live create's, whose first entry is the mode (0x83DBD7E0).
netPackInst_s* netPackPinataEggGetDOV1Pack();
netPackInst_s* netPackPinataEggGetDOV2Pack();
netPackInst_s* netPackPinataEggGetCreatePack();

}  // namespace detip::native::platform::online

namespace detip::native::player {

// The player the pinata code talks to (the player workspace at 0x83DBED4C: +4, +24, +48 and +52). Inlined by the
// original. (As in entity_state_pinata_anim2stand_pending.h.)
playerInst_s* playerInstGetCurrentPlayer();

// The player pinata's variant (g_player_pinata_variant, the byte at 0x83DBECB5). Written inline. (As in
// actor_body_pending.h.)
uint8_t* playerGetPlayerPinataVariant();

// playerNetSyncSendEggStats(tag, isWildcard, isTwin) (sub_82531840): an egg of the tag sent to the session's members.
void playerNetSyncSendEggStats(int32_t tag, uint32_t isWildcard, uint32_t isTwin);

}  // namespace detip::native::player

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null. (As in bif_pending.h.)
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::ui {

// uiLocTextArgListInit(), the tag's name added as an argument (uiLocTextArgListAddTagNameArg, sub_825B51A8) and the list
// released (uiLocTextArgListRelease, sub_825B4F78). (As in entity_strategy_pending_id05.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
void uiLocTextArgListAddTagNameArg(uiLocTextArgList_s* list, int32_t tag);
void uiLocTextArgListRelease(uiLocTextArgList_s* list);

// uiGameAvatarNewResident(avatar, a) (sub_825AE360): a new resident shown. (As in
// entity_scenecontrol_pinata_gardenparts_pending.h.)
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t a);

}  // namespace detip::native::ui
