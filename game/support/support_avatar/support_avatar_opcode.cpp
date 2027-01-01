// support_avatar_opcode, native: an fxNextGen asset run on an avatar by an opcode.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/fx/fx.h"
#include "game/scene/scene_access.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_avatar/support_avatar_pending.h"
#include "game/support/support_avatar/support_avatar_support.h"

namespace detip::native::support {

using namespace avatar_support;

namespace {

// The op code runtime's direction (+0x1C), which avatar_types.h leaves unnamed, and its flag.
constexpr uint32_t kRunTimeHasDirection = 0x20;

void SetRunTimeDirection(avatar::dbOpCodeRunTime_s* runTime, const ml::mlVec& direction) {
  std::memcpy(runTime->unknown_1C, &direction, sizeof(ml::mlVec));
}

}  // namespace

// meSetupRunTimeForAvatar(avatar, aid, runTime): the asset run in the avatar's scene with runTime, or without one with
// the shared run time filled from the avatar's position, rotation and facing; the emitter it made is marked to be
// deleted when done. The run's handle, -1 for none.
int32_t meSetupRunTimeForAvatar(avatar::avatarInst_s* avatar, const uint8_t* aid, avatar::dbOpCodeRunTime_s* runTime) {
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(avatar->scene.get());
  if (runTime == nullptr) {
    avatar::dbOpCodeRunTime_s* shared = avatar::avatarGetFxRunTime();
    shared->flags = 0;
    ml::mlVec vec;
    avatar::avatarPosGet(avatar, &vec);
    shared->wp = vec;
    shared->flags |= avatar::kRunTimeHasWp;
    ml::mlRot_s pyr;
    avatar::avatarRotGetPYR(avatar, &pyr);
    shared->pyr = pyr;
    shared->flags |= avatar::kRunTimeHasPYR;
    avatar::avatarRotGetDirectionVector(avatar, &vec);
    SetRunTimeDirection(shared, vec);
    shared->flags |= kRunTimeHasDirection;
    runTime = shared;
  }
  const int32_t handle = fx::fxNextGenSceneExecAsset(workspace, aid, runTime);
  if (handle != -1) {
    FlagEmitterDeleteWhenDone(workspace, handle);
  }
  return handle;
}
DETIP_NATIVE(sub_822896D0, meSetupRunTimeForAvatar);

}  // namespace detip::native::support
