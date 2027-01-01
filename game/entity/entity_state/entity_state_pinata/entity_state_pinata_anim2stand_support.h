#pragma once

// entity state pinata anim2stand, native: what the anim to stand state and its children share: the parts of an actor
// they reach (its juice and stats, its looping sound's channel, its game id), the patterns the original inlines in
// each of them (the look at disable counts, the stick translation modes, the state's anim to stand step, a game id
// cleared) and the live message steps of their net sync (a data buffer, a game id packed, the message sent to every
// connected member of the session).

#include <cstdint>

#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"
#include "game/entity/entity_support.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_sfx.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::anim2stand {

// The avatar's sound channel a state's looping sound plays on (its emitter at avatar +0x508).
inline constexpr uint32_t kLoopingSoundChannel = 4;

// supportPinataActorStateSfxStopLoopingSound, inlined: the looping sound's channel let go and the state's handle
// cleared. The original tests the handle's address, which is never null, so the channel is always let go.
inline void StopLoopingSound(avatar::avatarInst_s* actor, uint32_t* handle) {
  scene::sceneSfxUnitRelease(app::appSceneGetSfxWorkspace(actor->scene), &actor->_sfx.channelData[kLoopingSoundChannel].sfxUnit);
  *handle = 0;
}

// The scene effect behind an emitter handle fxNextGenSceneExecAsset returned: the scene's emitter list in bits 8 to
// 15, its slot in bits 0 to 7 (actor::FxEmitter in stage 1).
inline fx::fxNextGenEmitter_s* FxEmitter(app::appScene_s* scene, uint32_t handle) {
  fx::fxNextGenSceneWorkspace_s* workspace = app::appSceneGetFxNextGen(scene);
  return workspace->lists[(handle >> 8) & 0xFFu]->slots[handle & 0xFFu];
}

// fxNextGenEmitterRelease, inlined: the emitter stopped (its spawn period -1) and flagged to go once its particles
// are done.
inline void ReleaseFxEmitter(fx::fxNextGenEmitter_s* emitter) {
  emitter->spawnPeriod = -1.0f;
  emitter->flags |= fx::kEmitterDeleteWhenDone;
}

using pinatajuice::JuiceOf;

// The stats data of a stats unit, null for no unit.
inline stats::statsCommon_s* UnitStats(stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// pinataactorGetStats, inlined: the stats data of the pinata actor's own juice (its stats unit, actor +0xAD0).
inline stats::statsCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  return UnitStats(pinataactor::PinataActorOf(actor)->juice.statsUnit);
}

// pinataobjGetStats, inlined: the stats data of the juice the avatar points at (its +0x78, then the juice's +0x30).
inline stats::statsCommon_s* JuiceStats(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  return juice != nullptr ? UnitStats(juice->statsUnit) : nullptr;
}

// The four look at disable counts of a body moved by delta (actorBodyLookAtDisable / Enable with all bits, inlined).
inline void AddLookAtDisables(actor::actorBodyInst_s* body, uint8_t delta) {
  for (uint32_t i = 0; i < actor::kBodyLookAtReasons; ++i) {
    body->_lookAt.disabled[i] = static_cast<uint8_t>(body->_lookAt.disabled[i] + delta);
  }
}

// actorBodyInputSetBothStickTranslationModes(body, 1, 1), inlined.
inline void SetBothStickTranslationModes(actor::actorBodyInst_s* body) {
  body->_input.mainStickTranslationMode = 1;
  body->_input.subStickTranslationMode = 1;
}

// gameIdCompleteClear, inlined: no id, the key -1.
inline void ClearGameId(obj::gameIdComplete_s* id) {
  id->id = 0;
  id->key = 0xFF;
  id->unknown_03 = 0;
  id->save = 0;
}

// objIdIsLocal's answer as the original tests it: its low byte is -1 when this box owns the object.
inline bool IsLocalAnswer(uint32_t answer) {
  return static_cast<int8_t>(answer) == -1;
}

// The game id of an avatar (its objInst_s _id).
inline const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* avatar) {
  return &actor::AsObj(avatar)->_id.complete;
}

// entityStatePinataAnim2StandInstPreAnim, as each child inlines it: the state's clock moved on by the actor's step, the
// body's wanted rotation cleared but for its yaw, then the anim and the state updated.
inline void PreAnimStep(entityStatePinataAnim2StandInst_s* state, pad::padInfo_s* pad) {
  actor::actorBodyInst_s* body = state->state.body;
  state->state.time += body->actor->_timer.secs;
  actor::actorBodyRotationSetZeroWantedRotButKeepYaw(body);
  entityStatePinataAnim2Stand_meUpdateAnimation(state, EntityPinataBodyOf(body));
  entityStatePinataAnim2Stand_meUpdateState(state, pad);
}

// A look at a state keeps (the eat, drink and special on target states): a read stream (or its stub) finds the look
// at's node and, when there is one, makes the look at in the scene, reads it in and points field at it; any other
// stream writes the look at field points to, if there is one.
inline constexpr uint32_t kNodeSceneLookAt = 11008;

inline void SerialiseOwnedLookAt(serialise::serialiseStream_s* stream, Ptr<scene::sceneLookAt_s>* field, app::appScene_s* scene) {
  using namespace serialise;
  const uint32_t type = stream->streamType;
  if (type == kStreamRead || type == kStreamReadStub) {
    serialiseTreeNode_s* node = serialiseStreamReadFindStructureNodeX(stream, kNodeSceneLookAt, "lookAt", 1);
    if (node == nullptr) {
      return;
    }
    scene::sceneLookAt_s* lookAt = scene::sceneLookAtInsertBlank(app::appSceneGetLookAtWorkspace(scene));
    serialiseStreamReadBeginStructureX2(stream, node, lookAt, "lookAt", kNodeSceneLookAt);
    *field = lookAt;
    scene::sceneLookAt_Serialise(stream, lookAt);
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  scene::sceneLookAt_s* lookAt = *field;
  if (lookAt == nullptr) {
    return;
  }
  serialiseStreamWriteBeginStructureX(stream, lookAt, "lookAt", kNodeSceneLookAt, 1);
  scene::sceneLookAt_Serialise(stream, lookAt);
  serialiseStreamRW_EndStructureX2(stream);
}

// avatarSkeletonLookAtSet(actor, 0, lookAt, highest), inlined by the eat, drink and special on target states: the
// skeleton's look at effects wanted, and the head's first look at set at the highest priority unless a higher one
// holds it.
inline constexpr uint32_t kSkeletonEffectLookAts = 15;  // dbSkeletonEffect_LookAt1 to LookAt4
inline constexpr int32_t kLookAtPriorityHighest = 5;     // avatarSkeletonLookAtPriority_Highest

inline void SetHeadLookAt(avatar::avatarInst_s* actor, Ptr<scene::sceneLookAt_s>* lookAt) {
  actor->_skeleton.wantedEffectsMask = kSkeletonEffectLookAts;
  avatar::avatarSkeletonLookAt_s& head = actor->_skeleton.head[0];
  if (static_cast<int32_t>(head.priority) <= kLookAtPriorityHighest) {
    scene::sceneLookAt_s* current = *lookAt;
    head.priority = static_cast<uint32_t>(kLookAtPriorityHighest);
    head.doHitTest = 0;
    head.lookAt = current;
  }
}

// A state's look at moved to position, made first in the actor's scene when the state has none (an offset look at on
// no joint).
inline void PlaceLookAt(Ptr<scene::sceneLookAt_s>* field, avatar::avatarInst_s* actor, const ml::mlVec* position) {
  scene::sceneLookAt_s* lookAt = *field;
  if (lookAt == nullptr) {
    *field = scene::sceneLookAtInsertOffset(app::appSceneGetLookAtWorkspace(actor->scene), nullptr, -1, position);
    return;
  }
  lookAt->unit.offset.localOffset = *position;
  lookAt->unit.offset.jointId = -1;
  scene::sceneLookAtChangeOffset(lookAt, -1, &lookAt->unit.offset.localOffset);
}

// The live message steps of the states' net sync. The channel most pinata messages go on, the session key of the
// current session, and the states the session sends in (pinataactor's SendToSessionMembers, inlined).
inline constexpr uint32_t kLiveChannel = 6;
inline constexpr uint32_t kSessionKeyCurrent = 101;
inline constexpr uint32_t kGameIdBits = pinataactor::kGameIdBits;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

// The avatar's game id packed at the start of a message (the bits it takes are kGameIdBits).
inline void PackGameId(uint8_t* buffer, const avatar::avatarInst_s* avatar) {
  net::netPackCommonAvatarTo(buffer, GameIdOf(avatar), 0, 1);
}

using live::UnpackLiveMsg;
using live::SendToSessionMembers;

}  // namespace detip::native::entity::anim2stand
