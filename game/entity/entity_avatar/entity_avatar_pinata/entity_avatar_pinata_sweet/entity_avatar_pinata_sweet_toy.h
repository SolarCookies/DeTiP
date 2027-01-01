#pragma once

// entity_avatar_pinata_sweet_toy, native: the toy's functions stage 1 keeps in entity_avatar_pinata_sweet.cpp (the
// beta's PDB put them there by their link neighbours): its create net sync, its mode and parts messages, its parts'
// pack, unpack and apply, the host's net correction of every toy, its list, placing and user, its pods' and props'
// states and saves, and the train's construct, mode, anim, ticks, track follow and messages. Each is marked with its
// guest symbol where it is defined. A toy is an avatar::avatarInst_s; its own part is ToyOf(avatar) (the trap's
// folder lays the toy out, entity_avatar_pinata_trap_types.h). The functions the trap's pending header declares keep
// its signatures, the toy avatar first.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::platform::online {

struct liveMsg_s;  // a received live message

}  // namespace detip::native::platform::online

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::entity {

// The parts a toy sends (60 bytes on the guest): its track mode, train mode, position, yaw, anim and the anim's cycle,
// whether its anim is paused, its speed, the paving it is on, its next turn and its stored waypoint.
struct entityAvatarPinataToyPartsBlock_s {
  int32_t trackMode;                   // +0x00
  int32_t trainMode;                   // +0x04
  ml::mlVec pos;                       // +0x08
  float yaw;                           // +0x14
  uint32_t anim;                       // +0x18 kToyAnim*
  float cycle;                         // +0x1C
  uint32_t paused;                     // +0x20
  float speed;                         // +0x24
  Ptr<avatar::avatarInst_s> paving;    // +0x28 found by its game id
  uint32_t nextTurnRight;              // +0x2C
  ml::mlVec storedWp;                  // +0x30
};

// The parts as the pack, unpack and apply functions take them: the original's frame block, whose first 12 bytes they
// do not use.
struct entityAvatarPinataToyParts_s {
  uint8_t unknown_00[12];
  entityAvatarPinataToyPartsBlock_s block;  // +0x0C
};

// The toy's create params (368 bytes on the guest): the pinata avatar's, the toy's mode (+304) and its parts (+308).
struct entityAvatarPinataToyCreateParams_s {
  uint8_t pinataavatar[304];                // +0x000
  uint32_t mode;                            // +0x130
  entityAvatarPinataToyPartsBlock_s parts;  // +0x134
};


// The anims a train plays by number (the parts' anim): default, move, turn left, turn right, the turntable's spin.
inline constexpr uint32_t kToyAnimDefault = 0;
inline constexpr uint32_t kToyAnimMove = 1;
inline constexpr uint32_t kToyAnimTurnLeft = 2;
inline constexpr uint32_t kToyAnimTurnRight = 3;
inline constexpr uint32_t kToyAnimTurntableSpin = 4;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataToyPartsBlock_s) == 60 && offsetof(entityAvatarPinataToyParts_s, block) == 12);
static_assert(sizeof(entityAvatarPinataToyCreateParams_s) == 368 && offsetof(entityAvatarPinataToyCreateParams_s, parts) == 308);
#endif

// entity_avatar_pinata_sweet_toy.cpp
int32_t entityAvatarPinataToyPod_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyPod_s* pod);
int32_t entityAvatarPinataToyProp_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyProp_s* prop);
uint32_t entityAvatarPinataToyListAdd(avatar::avatarInst_s* toy);
void entityAvatarPinataToyPod_meTick(avatar::avatarInst_s* toy);
void entityAvatarPinataToyPod_meMessage(avatar::avatarInst_s* toy, obj::objMsg_s* msg);
void entityAvatarPinataToyPod_meOnToyEvent(avatar::avatarInst_s* toy, uint32_t user, uint32_t event);
void entityAvatarPinataToyPod_meSetState(avatar::avatarInst_s* toy, uint32_t state);
void entityAvatarPinataToyProp_meOnToyEvent(avatar::avatarInst_s* toy, uint32_t user, uint32_t event);
void entityAvatarPinataToyProp_meSetMode(avatar::avatarInst_s* toy, uint32_t mode);
void entityAvatarPinataToy_meSnapToGround(avatar::avatarInst_s* toy, uint32_t snap);
void entityAvatarPinataToy_meSetUser(avatar::avatarInst_s* toy, avatar::avatarInst_s* user);
uint32_t entityAvatarPinataToyTrain_meInstConstruct(avatar::avatarInst_s* toy, const obj::objParams_s* params, int32_t loading);
void entityAvatarPinataToyTrainSetAnim(avatar::avatarInst_s* toy, uint32_t anim, float cycle);
void entityAvatarPinataToySetParts(avatar::avatarInst_s* toy, entityAvatarPinataToyParts_s* parts);
void entityAvatarPinataToyTrainSetMode(avatar::avatarInst_s* toy, uint32_t mode);
void entityAvatarPinataToyTrainOnModeChange(avatar::avatarInst_s* toy, uint32_t previous, uint32_t mode);
void entityAvatarPinataToyTrainTickAvatar(avatar::avatarInst_s* toy, avatar::avatarInst_s* avatar);
void entityAvatarPinataToyTrainTick(avatar::avatarInst_s* toy);
uint32_t entityAvatarPinataToyTrainFollowTrack(avatar::avatarInst_s* toy, avatar::avatarInst_s* paving);
void entityAvatarPinataToyTrainMessage(avatar::avatarInst_s* toy, obj::objMsg_s* msg);

// The toys' list (g_entityAvatarPinataToyPack, 0x83DBDA94: a dsList2_s of the toys at +32), native only: the list's
// owner. gameLiveMainInit constructs it (dsList2ConstructX, a pointer a block, eight blocks a step).
ds::dsList2_s* entityAvatarPinataToyGetToyList();

// entity_avatar_pinata_sweet_toy_netsync.cpp
uint32_t entityAvatarPinataToyNetSyncGetCreateSize(const obj::objInst_s* inst);
uint32_t entityAvatarPinataToyNetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataToyNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataToyNetSyncUnpackCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* offset);
obj::objInst_s* entityAvatarPinataToyNetSyncCreateExecute(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params);
void entityAvatarPinataToyNetSyncSendMode(avatar::avatarInst_s* toy, uint32_t mode);
void entityAvatarPinataToyNetSyncHandleMode(avatar::avatarInst_s* toy, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataToyNetSyncSendParts(avatar::avatarInst_s* toy);
void entityAvatarPinataToyNetSyncHandleParts(avatar::avatarInst_s* toy, platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataToyNetSyncHandleTargetedParts(platform::online::liveMsg_s* msg, uint32_t offset);
void entityAvatarPinataToyNetSyncPackParts(avatar::avatarInst_s* toy, uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataToyNetSyncUnpackParts(avatar::avatarInst_s* toy, entityAvatarPinataToyParts_s* parts, const uint8_t* buffer, uint32_t* offset);
void entityAvatarPinataToyNetSyncSendAllParts();

}  // namespace detip::native::entity
