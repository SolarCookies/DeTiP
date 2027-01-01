// fx_nextgen_scene, native: the scene's emitter slots: a new emitter put in the first free slot of a level (or a lower
// one), and an effect asset run.

#include "game/asset/asset.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kSecondSet = 3;  // the second set of lists follows the first three

}  // namespace

// fxNextGenAllocEmitterSlot(workspace, level, program, aid, capacity, pos, rot, second): a new emitter
// (fxNextGenEmitterCreateInSlot) in the first free slot of the level's list (of the second set of lists when asked),
// trying lower levels when it is full or the emitter cannot be made. Returns the slot as the list in the high byte
// and the index in the low byte, or -1.
int32_t fxNextGenAllocEmitterSlot(fxNextGenSceneWorkspace_s* workspace, int32_t level, const fxNextGenOpCode_s* program, const uint8_t* aid, uint32_t capacity, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t second) {
  for (; level >= 0; --level) {
    fxNextGenEmitterGroup_s* group = second != 0 ? workspace->lists[level + kSecondSet] : workspace->lists[level];
    const int32_t count = group->count;
    if (count <= 0) {
      continue;
    }
    int32_t index = 0;
    while (group->slots[index] != nullptr) {
      ++index;
      if (!(index < count)) {
        break;
      }
    }
    if (index >= count) {
      continue;
    }
    group->slots[index] = fxNextGenEmitterCreateInSlot(workspace, program, aid, capacity, pos, rot);
    if (group->slots[index] == nullptr) {
      continue;
    }
    const uint32_t list = second != 0 ? static_cast<uint32_t>(level) + kSecondSet : static_cast<uint32_t>(level);
    return static_cast<int32_t>(((list << 8) & 0xFF00u) | (static_cast<uint32_t>(index) & 0xFFu));
  }
  return -1;
}
DETIP_NATIVE(sub_822211D0, fxNextGenAllocEmitterSlot);

// fxNextGenSceneExecAsset(workspace, aid, runTime): an effect asset opened and its emitter stream run on the scene,
// then closed. Returns the workspace's last made slot, or -1 without the asset.
int32_t fxNextGenSceneExecAsset(fxNextGenSceneWorkspace_s* workspace, const uint8_t* aid, const avatar::dbOpCodeRunTime_s* runTime) {
  const fxNextGenOpCode_s* asset = static_cast<const fxNextGenOpCode_s*>(asset::assetManOpen_821D1CD0(aid));
  if (asset == nullptr) {
    return -1;
  }
  const fxNextGenOpCode_s* cursor = asset;
  fxNextGenEmitterOpcodeReExecEmitter(workspace, nullptr, &cursor, nullptr, nullptr, nullptr, runTime);
  assetManCloseData(asset);
  return workspace->lastHandle;
}
DETIP_NATIVE(sub_822212E8, fxNextGenSceneExecAsset);

// fxNextGenSceneLetEmitterGo(workspace, handle) (native only: the original inlines it, as the bif plant's soil effect
// ends): the emitter behind a handle (list handle >> 8, slot handle & 0xFF) stops spawning and is deleted once done.
void fxNextGenSceneLetEmitterGo(fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const fxNextGenEmitterGroup_s* group = workspace->lists[(static_cast<uint32_t>(handle) >> 8) & 0xFFu];
  fxNextGenEmitter_s* emitter = group->slots[static_cast<uint32_t>(handle) & 0xFFu];
  emitter->spawnPeriod = kPeriodStopped;
  emitter->flags |= kEmitterDeleteWhenDone;
}

}  // namespace detip::native::fx
