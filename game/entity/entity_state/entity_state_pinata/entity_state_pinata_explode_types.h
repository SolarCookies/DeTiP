#pragma once

// entity state pinata explode, native (stage 2): the explode state (class 79), a pinata burst into pieces that the
// player can steer about and that reform it when they arrive (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_explode.cpp). The state is 512 bytes on the guest, its parameters 464 (entityStatePinataExplode
// meGetSize, 8241ACC0); offsets from entityStatePinataExplodeInst_Serialise (8241B2C8). The pieces' structure is the
// support module's, laid out in entity_state_pinata_fly_pending.h until that module goes native.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_pending.h"
#include "game/entity/entity_types.h"

namespace detip::native::fx {

struct effectPinataReform;  // the reform effect (game/fx/fx_types.h)

}  // namespace detip::native::fx

namespace detip::native::entity {

// The bytes of the reform textures' asset id texts.
inline constexpr uint32_t kExplodeTextureAidSize = 128;

// entityStatePinataExplodeInst_s: the explode state (512 bytes on the guest).
struct entityStatePinataExplodeInst_s {
  actor::actorStateInst_s state;                             // +0x000
  support::supportPinataAvatarExplodeReform_s explode;       // +0x080 the pieces and their reform
  float moveSpeed;                                           // +0x0F0 the pieces' speed under the stick
  char reformShaftTexture[kExplodeTextureAidSize];           // +0x0F4 assetId_s text
  char reformParticleTexture[kExplodeTextureAidSize];        // +0x174 assetId_s text
  Ptr<fx::effectPinataReform> effect;                        // +0x1F4
  float timeout;                                             // +0x1F8 seconds until the actor is removed
  uint8_t unknown_1FC[4];                                    // +0x1FC
};

// entityStatePinataExplodeParams_s: what an explode state is made from (464 bytes on the guest).
struct entityStatePinataExplodeParams_s {
  actor::actorStateParams_s state;                           // +0x000
  uint8_t unknown_C8[8];                                     // +0x0C8
  char reformShaftTexture[kExplodeTextureAidSize];           // +0x0D0
  char reformParticleTexture[kExplodeTextureAidSize];        // +0x150
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(support::supportAvatarExplode_s) == 56 && sizeof(support::supportPinataAvatarExplodeReform_s) == 112);
static_assert(offsetof(support::supportPinataAvatarExplodeReform_s, reformMode) == 0x40 && offsetof(support::supportPinataAvatarExplodeReform_s, arrived) == 0x64);
static_assert(sizeof(entityStatePinataExplodeInst_s) == 512 && offsetof(entityStatePinataExplodeInst_s, moveSpeed) == 0xF0);
static_assert(offsetof(entityStatePinataExplodeInst_s, effect) == 0x1F4 && offsetof(entityStatePinataExplodeInst_s, timeout) == 0x1F8);
static_assert(sizeof(entityStatePinataExplodeParams_s) == 464 && offsetof(entityStatePinataExplodeParams_s, reformParticleTexture) == 0x150);
#endif

}  // namespace detip::native::entity
