// bif_part_group_branch_emitter, native: a branch's fx emitter (the water effect), released and given a rate.
//
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/fx/fx_types.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// The emitter's flag that releases it (no more spawns, deleted once its particles are done) and the spawn period of a
// stopped emitter.
constexpr uint32_t kEmitterReleasing = fx::kEmitterDeleteWhenDone;
constexpr float kReleasePeriod = fx::kPeriodStopped;  // 0x820F5ABC

// The scene's fx emitter of a slot handle: the list in bits 8 to 15 (of the handle shifted as a signed word), the slot
// in bits 0 to 7.
fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, int32_t handle) {
  const fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  const uint32_t list = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  return workspace->lists[list]->slots[slot];
}

}  // namespace

// bifPartGroupBranchEmitterRelease(emitter): a live emitter told to release (no more spawns) and forgotten.
void bifPartGroupBranchEmitterRelease(bifPartGroupBranchEmitter_s* emitter) {
  const int32_t handle = emitter->handle;
  if (handle == -1) {
    return;
  }
  app::appScene_s* scene = avatar::avatarInstGetScene(emitter->avatar);
  if (scene == nullptr) {
    return;
  }
  fx::fxNextGenEmitter_s* fx = FxEmitter(scene, handle);
  fx->spawnPeriod = kReleasePeriod;
  fx->flags |= kEmitterReleasing;
  emitter->handle = -1;
}
DETIP_NATIVE(sub_822B3140, bifPartGroupBranchEmitterRelease);

// meSetFxEmitterReleaseRate(emitter, rate): the emitter's rate kept, and its spawn period set to one over a positive
// rate (the time to the next spawn cut to it), or to the rate itself otherwise.
void meSetFxEmitterReleaseRate(bifPartGroupBranchEmitter_s* emitter, float rate) {
  fx::fxNextGenEmitter_s* fx = FxEmitter(avatar::avatarInstGetScene(emitter->avatar), emitter->handle);
  emitter->rate = rate;
  if (!(rate > 0.0f)) {
    fx->spawnPeriod = rate;
    return;
  }
  const float left = fx->timer;
  const float period = 1.0f / rate;
  fx->spawnPeriod = period;
  if (left > period) {
    fx->timer = period;
  }
}
DETIP_NATIVE(sub_822B31A8, meSetFxEmitterReleaseRate);

// bifPartGroupBranchEmitter_Serialise(stream, emitter): an emitter (32 bytes): a read stream forgets its effect slot
// (-1), then rate. Always 1.
int32_t bifPartGroupBranchEmitter_Serialise(serialise::serialiseStream_s* stream, bifPartGroupBranchEmitter_s* emitter) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartGroupBranchEmitter_s)));
  emitter->handle = stream->streamType == kStreamRead ? -1 : emitter->handle;
  RWFloat(stream, &emitter->rate, "rate");
  return 1;
}
DETIP_NATIVE(sub_822B3218, bifPartGroupBranchEmitter_Serialise);

}  // namespace detip::native::bif
