#pragma once

// entity_avatar_pinata_contract, native: the contract's functions with native versions. Each is marked with its guest
// symbol where it is defined. A contract is an avatar::avatarInst_s; its own part is ContractOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_contract/entity_avatar_pinata_contract_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_contract.cpp
void entityAvatarPinataContract_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataContractClassFuncGet();
uint32_t entityAvatarPinataContract_meInstConstruct(avatar::avatarInst_s* inst);
void entityAvatarPinataContract_meInstTick(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataContract_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
void entityAvatarPinataContractSetMode(avatar::avatarInst_s* inst, int32_t mode);
int32_t entityAvatarPinataContractInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst);
void entityAvatarPinataContractInstall();  // native only: the getter put on the native object factory

// entity_avatar_pinata_contract_netsync.cpp (the contract's own; the file's competitor functions are declared in
// entity_avatar_pinata_cameratarget/entity_avatar_pinata_competitor.h)
void entityAvatarPinataContractNetSyncSendCollect(avatar::avatarInst_s* inst);

}  // namespace detip::native::entity
