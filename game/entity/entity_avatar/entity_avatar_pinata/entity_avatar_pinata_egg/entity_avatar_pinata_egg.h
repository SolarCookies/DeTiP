#pragma once

// entity_avatar_pinata_egg, native: the egg's functions, by the source file they mirror. Each is marked with its guest
// symbol where it is defined. An egg is an avatar::avatarInst_s; its own part is EggOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_egg/entity_avatar_pinata_egg_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_egg.cpp
void entityAvatarPinataEgg_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataEggClassFuncGet();
void entityAvatarPinataEgg_meAlertParent(avatar::avatarInst_s* inst, avatar::avatarInst_s* avatar, uint32_t what);
void entityAvatarPinataEgg_meStartFx(avatar::avatarInst_s* inst);
void entityAvatarPinataEgg_meInstDestruct(avatar::avatarInst_s* inst);
void entityAvatarPinataEgg_meLoadBundlesForBaby(avatar::avatarInst_s* inst, uint32_t forceSync);
void entityAvatarPinataEggClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);
void entityAvatarPinataEggCreateFoodSource(avatar::avatarInst_s* inst, app::appScene_s* scene);
void entityAvatarPinataEgg_meExplode(avatar::avatarInst_s* a, avatar::avatarInst_s* egg, const ml::mlVec* origin, uint32_t b, int32_t quiet);
uint32_t entityAvatarPinataEgg_meInstConstruct(avatar::avatarInst_s* egg, const obj::objParams_s* params, int32_t fromNet);
void meSetupParents(avatar::avatarInst_s* egg, avatar::avatarInst_s* parent);
void entityAvatarPinataEgg_meEggDrop(avatar::avatarInst_s* egg, float step);
void entityAvatarPinataEggSetMode(avatar::avatarInst_s* egg, uint32_t mode, uint32_t send);
void entityAvatarPinataEgg_meInstTick(avatar::avatarInst_s* egg);
int32_t entityAvatarPinataEggInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* egg);
uint32_t entityAvatarPinataEgg_meInstMessage(avatar::avatarInst_s* egg, obj::objMsg_s* msg);
int32_t entityAvatarPinataEgg_meCreateBaby(avatar::avatarInst_s* egg, avatar::avatarInst_s* origin, int32_t special);

// The egg's fields other modules read and write inline (native only, unmarked; the scene controls' pending headers
// declare them): its dino data (+4860), its wildcard flag (+4840) and switch id (+4844), its twin flag (+4848) and the
// home the stork delivered it to (+3824).
entityAvatarPinataEggDino_s* entityAvatarPinataEggGetDino(avatar::avatarInst_s* egg);
uint32_t* entityAvatarPinataEggIsWildcard(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataEggWildcardSwitchId(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataEggIsTwin(avatar::avatarInst_s* avatar);
int32_t entityAvatarPinataEggSpeciesOf(int32_t firstTag, int32_t secondTag);
void entityAvatarPinataEggShowPatternOf(avatar::avatarInst_s* egg, int32_t species);
Ptr<avatar::avatarInst_s>* entityAvatarPinataEggGetHouse(avatar::avatarInst_s* egg);

// entity_avatar_pinata_egg/entity_avatar_pinata_egg_donetsync.cpp
uint32_t _entityAvatarPinataEggDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataEggDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataEggDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataEggDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// The version 1 create params' size (native only, unmarked): the guest's table points at the fence's function
// (823388D0), which natively reports the fence's own structure, so the egg reports its own.
uint32_t entityAvatarPinataEggDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_egg/entity_avatar_pinata_egg_dov2netsync.cpp
uint32_t _entityAvatarPinataEggDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataEggDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
// Native only: where version 2's create params keep the baby's tag, and the mode the one before it follows
// (entity_avatar_pinata_crate_tags.cpp).
uint32_t entityAvatarPinataEggDOV2BabyTagOffset();
uint32_t entityAvatarPinataEggDOV2ModeOffset();
void _entityAvatarPinataEggDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataEggDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataEggDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_egg/entity_avatar_pinata_egg_netsync.cpp
uint32_t _entityAvatarPinataEggNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataEggNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataEggNetSyncHandleAttach(avatar::avatarInst_s* parent, const obj::gameIdComplete_s* id, void* egg);
void entityAvatarPinataEggNetSyncPatchUpStorkCallback(avatar::avatarInst_s* stork, const obj::gameIdComplete_s* id, void* egg);
void entityAvatarPinataEggNetSyncPatchUpTargetHomeCallback(avatar::avatarInst_s* home, const obj::gameIdComplete_s* id, void* egg);
void entityAvatarPinataEggNetSyncSendMode(avatar::avatarInst_s* egg, uint32_t mode);
void entityAvatarPinataEggNetSyncSendAttach(avatar::avatarInst_s* egg, avatar::avatarInst_s* parent);
void entityAvatarPinataEggNetSyncSendDetach(avatar::avatarInst_s* egg);
void _entityAvatarPinataEggNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataEggNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataEggNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
uint32_t entityAvatarPinataEggNetSyncHandleDetach(avatar::avatarInst_s* egg, platform::online::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity
