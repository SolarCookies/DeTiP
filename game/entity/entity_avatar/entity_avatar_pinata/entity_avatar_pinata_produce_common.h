#pragma once

// entity_avatar_pinata_produce_common, native: what the produce classes (the seed, the bud, the fruit, the vegetable,
// the produce and the flower head) share on the scene's side: their juice's stats, the anim table call, the timers
// that run down by the frame's step, and their food source put on and taken off the scene's partition cube. Stage 1
// keeps these in the shared entity_avatar_support.h or repeats them in each class.
//
// The produce classes read the scene's structures (their food sources), so their files include the scene's headers and
// not entity_avatar_pending.h, whose game/avatar/avatar_pending.h stands in for the scene's structures differently. The
// pinata avatar's functions and the few of avatar_pending.h they all call are repeated here word for word; the net sync
// files, which need no scene, use entity_avatar_pinata_produce_net.h instead.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/anim/anim_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8) and liveSessionInstIsHosting(session) (sub_821C2158): nonzero when
// this box joined another's session, and when it hosts one. (As in game/avatar/avatar_pending.h and bif_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::obj {

// objIdIsLocal(key, save) (sub_822395B8). (As in game/avatar/avatar_pending.h.)
uint32_t objIdIsLocal(uint32_t key, uint32_t save);

}  // namespace detip::native::obj

namespace detip::native::pinatajuice {

// The juice's object functions the produce classes set, which the native juice leaves as unknown bytes or types
// otherwise: the place here call (+0x1A8; as in entity_avatar_pinata_bifplant_pending.h), the second impact call
// (+0x1B0, typed as onImpact; as in entity_avatar_pinata_crate_pending.h), the same slot set to the support module's
// impact handler, whose native type is not onImpact's (the vegetable's and the fruit's), and the set XZ call (+0x1B4,
// whose native type takes guest words; as in pinataactor_pending.h). Written inline.
using pinatajuicePlaceHereFunc = uint32_t (*)(avatar::avatarInst_s* avatar);
using pinatajuiceImpactHandlerFunc = uint32_t (*)(avatar::avatarInst_s* avatar, avatar::avatarInst_s* other, const ml::mlVec* pos, const ml::mlVec* dir, uint32_t b, uint32_t force, uint32_t threshold);
using pinatajuiceSetXZFunc = void (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos, const ml::mlRot_s* pyr);
void pinatajuiceInstSetPlaceHere(pinatajuiceInst_s* juice, pinatajuicePlaceHereFunc func);
void pinatajuiceInstSetOnImpactSecond(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc function);
void pinatajuiceInstSetHardImpactHandler(pinatajuiceInst_s* juice, pinatajuiceImpactHandlerFunc func);
void pinatajuiceInstSetOnSetXZ(pinatajuiceInst_s* juice, pinatajuiceSetXZFunc func);

}  // namespace detip::native::pinatajuice

namespace detip::native::pinataavatar {

// The pinata avatar's class, messages, tick and draw, its maturity, its y offset and its two net messages. (As in
// entity_avatar_pending.h.)
void pinataavatarClassFuncInit(pinataavatarFunc_s* funcs);
uint32_t _pinataavatarMessageHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg);
void pinataavatarInstTick(avatar::avatarInst_s* avatar);
int32_t pinataavatarInstDraw(avatar::avatarInst_s* avatar, const scene::sceneObjDrawParams_s* params);
void pinataavatarInstSetMature(avatar::avatarInst_s* avatar, uint32_t mature);
void pinataavatarSetYOffset(avatar::avatarInst_s* avatar);
void pinataavatarNetSyncSendHealthChange(avatar::avatarInst_s* avatar, uint32_t healthy);
void pinataavatarNetSyncSendModifySellabilityBasedOnFoodSource(avatar::avatarInst_s* avatar, uint32_t canSell);

}  // namespace detip::native::pinataavatar

namespace detip::native::support {

// supportPinataMsg_Send_AbilityModify(target, ability, state) (sub_82588BF8, native in support_pinata_msg.h, which
// cannot sit beside the support avatar headers' stand ins).
uint32_t supportPinataMsg_Send_AbilityModify(avatar::avatarInst_s* target, uint32_t ability, uint32_t state);

}  // namespace detip::native::support

namespace detip::native::entity::produce {

using avatar::avatarInst_s;

// The stats record of a produce avatar, of the kind Stats (its juice's stats unit, read through the pinata avatar's
// juice), null without one. The original reads the guest's address 0 plus the field without one; a native produce
// avatar has its stats.
template <typename Stats>
inline const Stats* StatsOf(const avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<Stats>(unit->common.get()) : nullptr;
}

using pinatajuice::JuiceOf;
using live::IsClient;

using live::IsHosting;
using avatar::IsLocal;

using avatar::PlayAnim;

// The mixer's first stream's controller paused once more (`step` 1) or once less (255), the mixer marked changed (as
// the original does inline on the mixer's +312, +316 and +348).
inline void MixerPauseStep(anim::animMixer_s* mixer, uint8_t step) {
  anim::animCtrl_s* ctrl = mixer->streamUnits.get()[0].anCtrl;
  if (ctrl != nullptr) {
    ctrl->paused = static_cast<uint8_t>(ctrl->paused + step);
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

// The original tests a timer's word before running it down, so a negative zero counts as running.
inline bool IsRunning(float timer) {
  return std::bit_cast<uint32_t>(timer) != 0;
}

// A timer less the avatar's step, held at 0 (fsel: a NaN stays). True once it is 0.
inline bool CountDown(const avatarInst_s* avatar, float* timer) {
  const float left = *timer - avatar->_timer.secs;
  const float held = std::max(left, 0.0f);
  *timer = held;
  return held == 0.0f;
}

// The scene's partition cube a food source is filed in (its manager's scene, +0xA58).
inline scene::scenePartitionCubeWorkspace_s* SourceCube(const scene::scenePinataFoodSource_s* source) {
  return &source->manager->scene->partition;
}

// A food source put back on its partition cube (enabled), and taken off it (its occupied cubes left).
inline void SourceBackInCube(scene::scenePinataFoodSource_s* source) {
  source->flags |= scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeUpdateOccupancy(SourceCube(source), &source->partition);
}

inline void SourceOffCube(scene::scenePinataFoodSource_s* source) {
  scene::scenePartitionCubeWorkspace_s* cube = SourceCube(source);
  source->flags &= ~scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeRemoveOccupancy(cube, &source->partition, &source->partition.occupiedMin, &source->partition.occupiedMax);
}

inline bool SourceInCube(const scene::scenePinataFoodSource_s* source) {
  return (source->flags & scene::kFoodSourceEnabled) != 0;
}

// The scene's food sources (the pinata workspace's, +0x4A00 then +0x87C).
inline scene::scenePinataFoodSourceWorkspace_s* FoodSources(app::appScene_s* scene) {
  return &scene->game->foodSource;
}

}  // namespace detip::native::entity::produce
