#pragma once

// support core, native: what the core support files share: the actor's body and mind of an avatar, the scene of a
// scene workspace unit, the emitter an effect handle names, the message send through an object's class, and the
// direction field of the op code runtime effects are started with.

#include <cstdint>
#include <cstring>
#include <new>
#include <type_traits>

#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_types.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/support/support_core_pending.h"

namespace detip::native::support::core {

// An avatar's actor body and mind (the avatar's actor part at +0x970 and +0x96C), as the support code reaches them.
inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->body;
}

inline actor::actorMindInst_s* MindOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->mind;
}

// The scene workspace's unit holding a scene, kAppSceneUnits when none does (the original walks the five units, 504
// bytes each from +0x90 of the workspace, comparing the unit's scene at +4).
inline uint32_t SceneUnitOf(const app::appScene_s* scene) {
  for (uint32_t unit = 0; unit < app::kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return unit;
    }
  }
  return app::kAppSceneUnits;
}

// The first unit of a scene type (appSceneId_e), kAppSceneUnits when none is.
inline uint32_t SceneUnitOfType(int32_t type) {
  for (uint32_t unit = 0; unit < app::kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == type) {
      return unit;
    }
  }
  return app::kAppSceneUnits;
}

// The emitter of an effect handle in a scene's effect workspace marked to be deleted once it is done (the emitter's
// flags at +0x20 or'd with 8), as the support files do once an asset made one.
inline void FlagEmitterDeleteWhenDone(const fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  fx::fxNextGenEmitter_s* emitter = fx::EmitterInSlot(workspace, handle);
  emitter->flags |= fx::kEmitterDeleteWhenDone;
}

// The op code runtime's direction (+0x1C, kRunTimeHasDirection), which avatar_types.h leaves unnamed.
inline constexpr uint32_t kRunTimeHasDirection = 0x20;

inline void SetRunTimeDirection(avatar::dbOpCodeRunTime_s* runTime, const ml::mlVec& direction) {
  std::memcpy(runTime->unknown_1C, &direction, sizeof(ml::mlVec));
}

using obj::SendMsg;

// Room for a message built in place, as the original builds one on its frame: objMsgInit clears the bytes its id's
// size gives, which may be more than the native struct of the message holds.
struct MsgStorage_s {
  alignas(8) uint8_t bytes[256];
};

// A message of type T (a bare objMsg_s, or a struct whose first member msg is one) made in the storage and initialised
// for its id.
template <typename T>
T* MsgInit(MsgStorage_s& storage, uint32_t id) {
  static_assert(sizeof(T) <= sizeof(MsgStorage_s::bytes));
  T* msg = new (storage.bytes) T{};
  if constexpr (std::is_same_v<T, obj::objMsg_s>) {
    obj::objMsgInit(msg, id);
  } else {
    obj::objMsgInit(&msg->msg, id);
  }
  return msg;
}

}  // namespace detip::native::support::core
