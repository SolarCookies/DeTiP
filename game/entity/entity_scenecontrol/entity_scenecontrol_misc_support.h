#pragma once

// entity scenecontrol misc, native: what the misc scene controllers (the boot sector, fx, ui and test controllers, and
// the small pinata ones: play, live, leaderboards, cursor control, factory, camera system, dummy player, digital
// objects, head camera, generator, net correct and intro video) share beyond entity_scenecontrol_support.h: the bounded
// string copy the original calls, the app scene stack's lookups it inlines, and the scene emitter behind a handle.

#include <cstddef>
#include <cstdint>

#include "game/app/app_access.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_pending.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity::scenecontrol {

// strncpy_s(dst, size, src, size - 1): at most size - 1 characters of src, then a terminator.
inline void CopyString(char* dst, std::size_t size, const char* src) {
  std::size_t i = 0;
  for (; i < size - 1 && src[i] != '\0'; ++i) {
    dst[i] = src[i];
  }
  dst[i] = '\0';
}

// A constructor slot the guest fills with ReturnOne (0x8237ACF8, IDA's dbLoctextInitLoctextAsset), a shared function
// of the entity avatars that answers 1. Stands for no function of this module, so it is not marked.
inline int32_t ReturnOneConstruct([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

// A message carrying an avatar (objMsgId_Scene_AvatarRemoved, 160, and the like).
struct entitySceneControlMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

using ml::RandomUnit;
using ml::NextRandomSeed;

// The app scene stack's units (five, the workspace at 0x83D26F70) and the scene id it gives a scene that is no unit's.
inline constexpr uint32_t kAppSceneUnits = 5;
inline constexpr int32_t kAppSceneIdNone = 29;

// The id of the app scene unit running `scene`, or kAppSceneIdNone (the original's inlined walk of the units).
inline int32_t AppSceneIdOf(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return kAppSceneIdNone;
  }
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return app::appSceneWorkspaceGetUnitType(unit);
    }
  }
  return kAppSceneIdNone;
}

using app::appSceneGetSceneInState;

// Whether the scene is a garden app scene (the unit running it is of id 1). Null is none.
inline bool IsGardenScene(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return false;
  }
  for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return app::appSceneWorkspaceGetUnitType(unit) == 1;
    }
  }
  return false;
}

// The scene emitter (an emitter of the particle system) behind a handle: the scene's emitter list handle >> 8 & 0xFF,
// its slot handle & 0xFF.
inline fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, uint32_t handle) {
  fx::fxNextGenSceneWorkspace_s* const workspace = app::appSceneGetFxNextGen(scene);
  const fx::fxNextGenEmitterGroup_s* const group = workspace->lists[(static_cast<uint32_t>(static_cast<int32_t>(handle) >> 8)) & 0xFFu];
  return group->slots[handle & 0xFFu];
}

}  // namespace detip::native::entity::scenecontrol
