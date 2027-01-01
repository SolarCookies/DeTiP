#pragma once

// pinataavatar net sync, native: the pinata avatar's create messages (stage 1 game/pinataavatar/pinataavatar_netsync.cpp,
// pinataavatar_donetsync.cpp and pinataavatar_dov2netsync.cpp): the create params each version unpacks into, and the
// functions besides the ones game/entity/entity_avatar/entity_avatar_pending.h already declares for the entity classes.
//
// The create params hold no pointers, so their layouts are the guest's in both pointer modes. Each entity class's own
// create params follow them (the fruit's entityAvatarPinataFruitCreateParams_s keeps them as bytes).

#include <cstddef>
#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveMsg_s;

}  // namespace detip::native::live

namespace detip::native::pinataavatar {

// pinataavatarNetSyncCreateParams_s: the live create's params (304 bytes): the generic head, the avatar's scene state,
// position and rotation, then the tag, the juice's create data, the impact's hit points and timer, whether it can be
// sold and its velocity.
struct pinataavatarNetSyncCreateParams_s {
  obj::objNetSyncCreateParams_s generic;              // +0x000 gameId.key the sending box (a record's scene)
  int32_t sceneState;                                 // +0x01C the app scene state it is made in
  ml::mlVec position;                                 // +0x020
  ml::mlRot_s rotation;                               // +0x02C
  int32_t tag;                                        // +0x038
  pinatajuice::pinatajuiceNetSyncCreateData_s juice;  // +0x03C
  uint32_t hitPoints;                                 // +0x118
  float successionTimer;                              // +0x11C
  uint32_t canSell;                                   // +0x120
  ml::mlVec velocity;                                 // +0x124 zero when none was sent
};

// pinataavatarDOV1NetSyncCreateParams_s: the version 1 create's params (272 bytes).
struct pinataavatarDOV1NetSyncCreateParams_s {
  uint8_t header[24];                                     // +0x000 the version 1 generic head
  int32_t sceneState;                                     // +0x018
  ml::mlVec position;                                     // +0x01C
  ml::mlRot_s rotation;                                   // +0x028
  int32_t tag;                                            // +0x034
  pinatajuice::pinatajuiceDOV1NetSyncCreateData_s juice;  // +0x038
  uint8_t unknown_E8[16];
  uint32_t hitPoints;                                     // +0x0F8
  float successionTimer;                                  // +0x0FC
  uint32_t canSell;                                       // +0x100
  ml::mlVec velocity;                                     // +0x104 the origin when none was sent
};

// pinataavatarDOV2NetSyncCreateParams_s: the version 2 create's params (200 bytes).
struct pinataavatarDOV2NetSyncCreateParams_s {
  uint8_t header[24];                                     // +0x000 the version 2 generic head
  ml::mlRot_s rotation;                                   // +0x018
  int32_t tag;                                            // +0x024
  pinatajuice::pinatajuiceDOV2NetSyncCreateData_s juice;  // +0x028
};

static_assert(sizeof(pinataavatarNetSyncCreateParams_s) == 304 && offsetof(pinataavatarNetSyncCreateParams_s, juice) == 60 && offsetof(pinataavatarNetSyncCreateParams_s, hitPoints) == 280);
static_assert(sizeof(pinataavatarDOV1NetSyncCreateParams_s) == 272 && offsetof(pinataavatarDOV1NetSyncCreateParams_s, juice) == 56 && offsetof(pinataavatarDOV1NetSyncCreateParams_s, hitPoints) == 248);
static_assert(sizeof(pinataavatarDOV2NetSyncCreateParams_s) == 200 && offsetof(pinataavatarDOV2NetSyncCreateParams_s, juice) == 40);

// pinataavatar_netsync.cpp (the class functions are in entity_avatar_pending.h)
void pinataavatarNetSyncCompressCanSellBasedOnFoodSourceTo(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset);
void pinataavatarNetSyncSendImpactInstantDestruction(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos);
void pinataavatarNetSyncHandleImpactInstantDestruction(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);
void pinataavatarNetSyncHandleModifySellabilityBasedOnFoodSource(avatar::avatarInst_s* avatar, const live::liveMsg_s* msg, uint32_t offset);

// pinataavatar_donetsync.cpp: the fruit's and the bud's version 2 create params size.
uint32_t _entityAvatarPinataFruitDOV2NetSyncGetCreateParamsSize(const obj::objNetSyncCreateParams_s* params);

}  // namespace detip::native::pinataavatar
