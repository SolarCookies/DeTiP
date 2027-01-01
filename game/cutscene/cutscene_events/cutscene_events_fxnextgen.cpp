// cutscene_events_fxnextgen, native: the events that start a particle emitter on a cutscene avatar (stage 1
// game/cutscene/cutscene_events/cutscene_events_fxnextgen.cpp), placed at one of its locators, a volume of its model
// or one of its joints.

#include <bit>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/cutscene/cutscene.h"
#include "game/fx/fx.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"

namespace detip::native::cutscene {

namespace {

constexpr float kForever = std::bit_cast<float>(0xC0000000u);  // -2, 0x82161104: the life of an emitter not timed

// The kinds of place an emitter goes to.
constexpr uint32_t kPlaceVolumeMask = 0;
constexpr uint32_t kPlaceLocatorId = 1;
constexpr uint32_t kPlaceJointId = 2;

// Where the emitter goes, what the op code run time keeps as its user data (0x82C3AEE8).
cutsceneEmitterPlace_s* EmitterPlace() {
  static cutsceneEmitterPlace_s place = {};
  return &place;
}

// The three events, which differ only in the kind of place and the locator id being a short.
void CreateEmitter(cutsceneStackNode_s* cutInst, const cutsceneEvent_CreateEmitter_Structure_s* events, int32_t startEndFlag, uint32_t kind) {
  if (startEndFlag != kEventStart) {
    return;
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const float probability = events->probability;
  const float roll = ml::mlRndInstStepOneToTwo(seed);
  if (roll - 1.0f > probability) {
    return;
  }
  avatar::avatarInst_s* const target = cutsceneInstGetAvatarFromTag(cutInst, events->tag);
  if (target == nullptr) {
    return;
  }
  cutsceneEmitterPlace_s* place = EmitterPlace();
  app::appScene_s* const scene = cutInst->ws->scene;
  place->kind = kind;
  place->avatar = target;
  if (kind == kPlaceLocatorId) {
    // The original copies the locator's first short (its high half) over the place's first short, keeping the rest.
    place->where = (events->locator & 0xFFFF0000u) | (place->where & 0xFFFFu);
  } else {
    place->where = events->locator;
  }
  avatar::dbOpCodeRunTime_s* const runTime = cutsceneEventsGetOpCodeRuntime(target, place);
  runTime->scale = target->scale.z * events->scale;
  runTime->flags |= avatar::kRunTimeHasScale;
  if (fx::fxNextGenSceneExecAsset(&scene->fxNextGen, events->emitterAid, runTime) != -1) {
    const float lifeTime = events->timed != 0 ? events->common.endSeconds - events->common.startSeconds : kForever;
    support::supportFxNextGenIfMadeThenSetEmitterQuick(scene, lifeTime);
  }
  if (events->sfxCue == 0) {
    return;
  }
  avatar::avatarSfxRequestExec(target, events->sfx, &events->sfxCue, nullptr, 0, 0, 1.0f);
}

}  // namespace

// cutsceneEventsFxNextGen_CreateEmitterLocatorId(cutInst, node, events, avatar, startEndFlag): at its start, and by
// the event's chance, the event's emitter on one of the tagged avatar's locators, scaled with it, for the event's
// length when timed; then its sound.
void cutsceneEventsFxNextGen_CreateEmitterLocatorId(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_CreateEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  CreateEmitter(cutInst, events, startEndFlag, kPlaceLocatorId);
}
DETIP_NATIVE(sub_821F5D30, cutsceneEventsFxNextGen_CreateEmitterLocatorId);

// cutsceneEventsFxNextGen_CreateEmitterVolumeMask(cutInst, node, events, avatar, startEndFlag): likewise, on the
// volumes of the avatar's model the mask picks.
void cutsceneEventsFxNextGen_CreateEmitterVolumeMask(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_CreateEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  CreateEmitter(cutInst, events, startEndFlag, kPlaceVolumeMask);
}
DETIP_NATIVE(sub_821F5EA0, cutsceneEventsFxNextGen_CreateEmitterVolumeMask);

// cutsceneEventsFxNextGen_CreateEmitterJointId(cutInst, node, events, avatar, startEndFlag): likewise, on one of the
// avatar's joints.
void cutsceneEventsFxNextGen_CreateEmitterJointId(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_CreateEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  CreateEmitter(cutInst, events, startEndFlag, kPlaceJointId);
}
DETIP_NATIVE(sub_821F6010, cutsceneEventsFxNextGen_CreateEmitterJointId);

// cutsceneEventsFxNextGen_CreateSceneEmitter(cutInst, node, events) (name proposed; event 4): the event's emitter run
// in the scene's effects with no run time, so on no avatar. No retail cutscene has the event.
void cutsceneEventsFxNextGen_CreateSceneEmitter(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_SceneEmitter_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  fx::fxNextGenSceneExecAsset(&cutInst->ws->scene->fxNextGen, events->emitterAid, nullptr);
}
DETIP_NATIVE(sub_821F5630, cutsceneEventsFxNextGen_CreateSceneEmitter);

}  // namespace detip::native::cutscene
