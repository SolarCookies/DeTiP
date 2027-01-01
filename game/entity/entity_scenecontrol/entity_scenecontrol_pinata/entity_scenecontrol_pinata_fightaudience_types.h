#pragma once

// entity_scenecontrol_pinata_fightaudience, native: the pinata fight audience scene controller's structures: the
// animals that gather round a fight, one list per fighter they support (240 bytes on the guest, as its serialiser gives
// it), and what it is made from (216 bytes).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFight2Inst_s;  // the fight (entity_scenecontrol_pinata_fight2_types.h)

// fightAudienceUnit_s: one member of the audience (52 bytes, fightAudienceUnit_Serialise).
struct fightAudienceUnit_s {
  Ptr<avatar::avatarInst_s> actor;   // +0x00
  uint32_t inPosition;               // +0x04
  uint32_t supportIndex;             // +0x08 the side (fighter) it backs
  uint32_t afterFightAction;         // +0x0C it reacted after the fight
  uint32_t startFight;               // +0x10 it wants a fight of its own
  uint32_t runDoSomething;           // +0x14 it goes back to its own business when it leaves
  ml::mlVec position;                // +0x18 its place round the stage
  uint32_t acceptedInvite;           // +0x24
  uint32_t parentChildIsFighting;    // +0x28
  uint32_t isBeingRemoved;           // +0x2C
  uint32_t watchingDistraction;      // +0x30
};

// The audience's modes (entitySceneControlPinataFightAudience_meSetMode).
enum entitySceneControlPinataFightAudienceMode_e : int32_t {
  kAudienceModeGather = 0,
  kAudienceModeMoving = 1,
  kAudienceModeWatching = 2,
  kAudienceModeReacting = 3,
  kAudienceModeDispersing = 4,
  kAudienceModeDistracted = 5,
};

// entitySceneControlPinataFightAudienceInst_s: the audience.
struct entitySceneControlPinataFightAudienceInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<entitySceneControlPinataFight2Inst_s> fight2Controller;  // +0xA0
  int32_t audienceCount;                                       // +0xA4 the members still in place
  int32_t mode;                                                // +0xA8 entitySceneControlPinataFightAudienceMode_e
  int32_t maxFightAbility;                                     // +0xAC the better fighter's fight ability
  ds::dsList2_s fighterSupport[2];                             // +0xB0 fightAudienceUnit_s, one list per fighter
  uint32_t winnerIndex;                                        // +0xD8 the side whose fighter won
  uint32_t loserIndex;                                         // +0xDC
  Ptr<avatar::avatarInst_s> distractionActor;                  // +0xE0
  float searchTimer;                                           // +0xE4 the next search for members
  uint32_t annoyed;                                            // +0xE8 the player annoyed the audience
  uint32_t stillWatching;                                      // +0xEC
};

// entitySceneControlPinataFightAudienceParams_s: the fight the audience watches.
struct entitySceneControlPinataFightAudienceParams_s {
  scene::sceneControlObjParams_s base;
  Ptr<entitySceneControlPinataFight2Inst_s> fight;  // +0xD0
  uint8_t unknown_D4[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(fightAudienceUnit_s) == 52 && offsetof(fightAudienceUnit_s, position) == 24 && offsetof(fightAudienceUnit_s, watchingDistraction) == 48);
static_assert(sizeof(entitySceneControlPinataFightAudienceInst_s) == 240 && offsetof(entitySceneControlPinataFightAudienceInst_s, fighterSupport) == 0xB0 && offsetof(entitySceneControlPinataFightAudienceInst_s, winnerIndex) == 0xD8);
static_assert(offsetof(entitySceneControlPinataFightAudienceInst_s, searchTimer) == 0xE4 && sizeof(entitySceneControlPinataFightAudienceParams_s) == 216);
#endif

}  // namespace detip::native::entity::scenecontrol
