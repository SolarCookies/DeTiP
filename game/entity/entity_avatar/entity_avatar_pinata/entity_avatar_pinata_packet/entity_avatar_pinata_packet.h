#pragma once

// entity_avatar_pinata_packet, native: the packet's functions with native versions. Each is marked with its guest
// symbol where it is defined. A packet is an avatar::avatarInst_s; its own part is PacketOf(avatar).

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// entity_avatar_pinata_packet.cpp
obj::objFunc_s* entityAvatarPinataPacketClassFuncGet();
void entityAvatarPinataPacket_meGetSize(obj::objSizeInfo_s* sizeInfo);  // native only: the guest's table shares the fence's
void entityAvatarPinataPacket_meCreateContents(avatar::avatarInst_s* packet);
void entityAvatarPinataPacket_meRemoveContents(avatar::avatarInst_s* packet);
uint32_t entityAvatarPinataPacket_meInstConstruct(avatar::avatarInst_s* packet);
void entityAvatarPinataPacket_meInstTick(avatar::avatarInst_s* packet);
void entityAvatarPinataPacketSetThinOrFat(avatar::avatarInst_s* packet, uint32_t thinOrFat, uint32_t action);
void entityAvatarPinataPacketSetTargetEx(avatar::avatarInst_s* packet, const ml::mlVec* target, uint32_t force);
int32_t entityAvatarPinataPacketInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* packet);
void entityAvatarPinataPacket_meSetMode(avatar::avatarInst_s* packet, int32_t mode);
uint32_t entityAvatarPinataPacket_meInstMessage(avatar::avatarInst_s* packet, obj::objMsg_s* msg);
void entityAvatarPinataPacketCreateContentsHere(avatar::avatarInst_s* packet);
void entityAvatarPinataPacketRemoveContentsHere(avatar::avatarInst_s* packet);
void entityAvatarPinataPacketInstall();  // native only: the getter put on the native object factory

}  // namespace detip::native::entity
