#pragma once

// avatar, native: what the emitter and callout files share about an avatar's emitter units: the inlined list unlink,
// the scene effect behind a handle and the tail every insert function ends with.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_types.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::avatar::emitter {

// The time a stopped effect is given (0x820F5ABC).
inline constexpr float kStopped = -1.0f;

// The scene effect (an emitter of the particle system) behind a handle: the scene's emitter list handle >> 8 & 0xFF,
// its slot handle & 0xFF.
inline fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, uint32_t handle) {
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  const fx::fxNextGenEmitterGroup_s* group = workspace->lists[(static_cast<uint32_t>(static_cast<int32_t>(handle) >> 8)) & 0xFFu];
  return group->slots[handle & 0xFFu];
}

// The effect told to stop: its spawn period set to stopped and its delete when done flag set.
inline void StopFx(fx::fxNextGenEmitter_s* fx, float stopped) {
  const uint32_t flags = fx->flags;
  fx->spawnPeriod = stopped;
  fx->flags = flags | fx::kEmitterDeleteWhenDone;
}

// dsLinkedListNode_s removal, inlined: the neighbours linked past the node, the node cleared.
inline void Unlink(avatarEmitterUnit_s* unit) {
  ds::dsLinkedListNode_s& node = unit->listNode;
  if (node.prevPtr != nullptr) {
    node.prevPtr->nextPtr = node.nextPtr;
  }
  if (node.nextPtr != nullptr) {
    node.nextPtr->prevPtr = node.prevPtr;
  }
  node.prevPtr = nullptr;
  node.nextPtr = nullptr;
}

// The end of every insert: a one shot unit whose effect is not set to follow is created at once and freed (0);
// otherwise the unit's unique id.
inline uint32_t CreateIfOneShot(avatarInst_s* inst, avatarEmitterUnit_s* unit) {
  const uint32_t flags = unit->flags;
  if ((flags & kEmitterFlagOneShot) == 0 || (flags & kEmitterFlagFollowPosition) != 0) {
    return unit->uniqueId;
  }
  Unlink(unit);
  meActuallyCreateEmitter(inst, unit);
  gl::glMemFree(unit);
  return 0;
}

// The run time's scale taken by a joint or volume unit, when it has one.
inline void TakeRunTimeScale(avatarEmitterUnit_s* unit, const dbOpCodeRunTime_s* runTime) {
  if (runTime != nullptr && (runTime->flags & kRunTimeHasScale) != 0) {
    unit->scale = runTime->scale;
  }
}

}  // namespace detip::native::avatar::emitter
