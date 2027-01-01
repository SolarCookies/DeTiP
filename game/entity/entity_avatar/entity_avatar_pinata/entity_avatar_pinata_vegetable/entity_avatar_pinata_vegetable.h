#pragma once

// entity_avatar_pinata_vegetable, native: the vegetable's functions by the source file they mirror, each marked with
// its guest symbol where it is defined. A vegetable is an avatar::avatarInst_s; its own part is VegetableOf(avatar).
//
// Native only and unmarked:
// - entityAvatarPinataVegetableInstall, which puts the class's getter on the native object factory and its _Serialise
//   on its node type.
// - entityAvatarPinataVegetableInsertFoodSource(vegetable, scene), the food source the net sync creates make in a
//   scene's garden (inlined in the original), so the net sync files need no scene structures.
// - The accessors game/bif's bif_pending.h declares for the vegetable's fields (entityAvatarPinataVegetableGetOffset and
//   the rest), which the original writes inline; they are defined with the class (entity_avatar_pinata_vegetable.cpp).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_vegetable.cpp
uint32_t _entityAvatarPinataVegetableInstConstruct(avatar::avatarInst_s* veg, const obj::objParams_s* params, int32_t loading);
int32_t entityAvatarPinataVegetableInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* veg);
void _entityAvatarPinataVegetableInstDestruct(avatar::avatarInst_s* veg);
void _entityAvatarPinataVegetableKilledBySpade(avatar::avatarInst_s* veg);
void _entityAvatarPinataVegetableUnSquash(avatar::avatarInst_s* veg);
void meSetVegAbilities(avatar::avatarInst_s* veg, uint32_t on, uint32_t eatable, uint32_t extra);
void _entityAvatarPinataVegetableSetMode(avatar::avatarInst_s* veg, int32_t mode);

void entityAvatarPinataVegetableInstall();
void entityAvatarPinataVegetableInsertFoodSource(avatar::avatarInst_s* veg, app::appScene_s* scene);

// entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_class.cpp
void entityAvatarPinataVegetable_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataVegetableClassFuncGet();
void entityAvatarPinataVegetableClassFuncInit(pinataavatar::pinataavatarFunc_s* funcs);

// entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_donetsync.cpp
uint32_t _entityAvatarPinataVegetableDOV1NetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataVegetableDOV1NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataVegetableDOV1NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataVegetableDOV1NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_seed/entity_avatar_pinata_seed_netsync.cpp (where stage 1 keeps it)
uint32_t _entityAvatarPinataVegetableDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_dov2netsync.cpp
uint32_t _entityAvatarPinataVegetableDOV2NetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataVegetableDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataVegetableDOV2NetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataVegetableDOV2NetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataVegetableDOV2NetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_message.cpp
void entityAvatarPinataVegetableSetJuiceValue(avatar::avatarInst_s* vegetable);
uint32_t entityAvatarPinataVegetable_meHandleSceneInsertMsg(avatar::avatarInst_s* veg, obj::objMsg_s* msg);
void entityAvatarPinataVegetable_meHandleSetOwnerMsg(avatar::avatarInst_s* veg, obj::objMsg_s* msg);
uint32_t entityAvatarPinataVegetable_meHandleImpactMsg(avatar::avatarInst_s* veg, obj::objMsg_s* msg);
void meSetStemmedLandPyr(avatar::avatarInst_s* veg);
uint32_t _entityAvatarPinataVegetableMessageHandler(avatar::avatarInst_s* veg, obj::objMsg_s* msg);

// entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_netsync.cpp
uint32_t _entityAvatarPinataVegetableNetSyncGetCreateSize(const obj::objInst_s* inst);
void _entityAvatarPinataVegetableNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataVegetableNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataVegetableNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

// entity_avatar_pinata_vegetable/entity_avatar_pinata_vegetable_tick.cpp
void _entityAvatarPinataVegetableInstTick(avatar::avatarInst_s* inst);

// The vegetable's fields game/bif writes inline (bif_pending.h): its offset to the second locator (the pinata avatar's
// velocity, +3272), its wanted mode (+3792), its next wanted mode (+3796) and whether it tells the animals when it
// rests (+4768).
ml::mlVec* entityAvatarPinataVegetableGetOffset(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartA(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartB(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetStartC(avatar::avatarInst_s* avatar);

// The fields a picked plant and a dug up booty set on a vegetable in place (the plant's and the strategies' pending
// headers declare them): its lifespan block (+3780), its land anim name (+3820), whether it came from a plant
// (+3872), its two juice value scales (+3812 and +3816), its size (+4764), and the same wanted mode, anim name and
// notify flag under the strategies' names.
bif::bifLifespan_s* entityAvatarPinataVegetableGetLifespan(avatar::avatarInst_s* avatar);
char* entityAvatarPinataVegetableGetAnimName(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataVegetableGetWord3872(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableGetValueA(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableGetValueB(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableGetSize(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataVegetableMode3792(avatar::avatarInst_s* vegetable);
const char* entityAvatarPinataVegetableAnimLabel(const avatar::avatarInst_s* vegetable);
uint32_t* entityAvatarPinataVegetableNotifyOnRest(avatar::avatarInst_s* vegetable);

}  // namespace detip::native::entity

namespace detip::native::entity::vegetable {

// ReturnOne(avatar) (rex_dbLoctextInitLoctextAsset, sub_8237ACF8): answers 1; the produce juices take it as their place
// here call (the original takes no argument; the native call slot passes the avatar).
uint32_t ReturnOne(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity::vegetable
