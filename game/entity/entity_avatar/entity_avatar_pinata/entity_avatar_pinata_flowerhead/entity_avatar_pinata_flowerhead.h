#pragma once

// entity_avatar_pinata_flowerhead, native: the flower head's functions by the source file they mirror, each marked
// with its guest symbol where it is defined. A head is an avatar::avatarInst_s; its own part is FlowerHeadOf(avatar).
//
// Native only and unmarked:
// - entityAvatarPinataFlowerHeadInstall, which puts the class's getter on the native object factory and its
//   _Serialise on its node type.
// - The accessors game/bif's bif_pending.h declares for the head's fields (entityAvatarPinataFlowerHeadGetSpeed and the
//   rest), which the original reads inline; they are defined with the class (entity_avatar_pinata_flowerhead.cpp).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_flowerhead.cpp
void entityAvatarPinataFlowerHead_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataFlowerHeadClassFuncGet();
void entityAvatarPinataFlowerHead_meInstDestruct(avatar::avatarInst_s* head);
void _entityAvatarPinataFlowerHeadUnSquash(avatar::avatarInst_s* head);
void entityAvatarPinataFlowerHeadCreateFoodSource(avatar::avatarInst_s* head, app::appScene_s* scene);
void meSetHeadAbilities(avatar::avatarInst_s* head, uint32_t on, uint32_t extra);
void entityAvatarPinataFlowerHead_meAttract(avatar::avatarInst_s* head, avatar::avatarInst_s* avatar);
uint32_t entityAvatarPinataFlowerHead_meInstConstruct(avatar::avatarInst_s* head, const obj::objParams_s* params, int32_t fromNet);
int32_t entityAvatarPinataFlowerHeadInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* head);
void entityAvatarPinataFlowerHead_meInstTick(avatar::avatarInst_s* head);
void entityAvatarPinataFlowerHead_meHandleSetOwnerMsg(avatar::avatarInst_s* head, obj::objMsg_s* msg);
void entityAvatarPinataFlowerHeadSetMode(avatar::avatarInst_s* head, int32_t mode);
uint32_t entityAvatarPinataFlowerHead_meInstMessage(avatar::avatarInst_s* head, obj::objMsg_s* msg);

// entity_avatar_pinata_flowerhead/entity_avatar_pinata_flowerhead_netsync.cpp
uint32_t _entityAvatarPinataFlowerHeadNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t _entityAvatarPinataFlowerHeadNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
uint32_t _entityAvatarPinataHomeDOV1NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void _entityAvatarPinataFlowerHeadNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void _entityAvatarPinataFlowerHeadNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* _entityAvatarPinataFlowerHeadNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);

void entityAvatarPinataFlowerHeadInstall();

// The head's fields game/bif writes inline (bif_pending.h): its speed (the pinata avatar's velocity, +3272), wanted mode
// (+3784), timer (+3800), fire off particles (+3804), colour displacement (+3808), food source (+3812), notify animals
// on rest (+4692) and special ability (+4696).
ml::mlVec* entityAvatarPinataFlowerHeadGetSpeed(avatar::avatarInst_s* avatar);
int32_t* entityAvatarPinataFlowerHeadGetWantedMode(avatar::avatarInst_s* avatar);
float* entityAvatarPinataFlowerHeadGetTimer(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataFlowerHeadGetFireOffParticles(avatar::avatarInst_s* avatar);
Ptr<bif::bifColourDisp_s>* entityAvatarPinataFlowerHeadGetColourDisp(avatar::avatarInst_s* avatar);
Ptr<scene::scenePinataFoodSource_s>* entityAvatarPinataFlowerHeadGetFoodSource(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataFlowerHeadGetNotifyAnimalsOnRest(avatar::avatarInst_s* avatar);
uint32_t* entityAvatarPinataFlowerHeadGetSpecialAbility(avatar::avatarInst_s* avatar);

}  // namespace detip::native::entity
