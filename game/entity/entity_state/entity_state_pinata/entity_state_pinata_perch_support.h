#pragma once

// entity state pinata, native: what the concentrate, give drugs, help, hidden, human rocket, paralysed, perch, perform
// trick, squash and test anim state files share: the headers they call through, the body flags and constants they
// name, and the small steps the original inlines into most of them (the state's clock, the owning box test, the look at
// disable counts, the accessory model's flag bits and the state picked after a stand transition).

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_body/actor_body_support.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch_pending.h"
#include "game/entity/entity_support.h"
#include "game/ml/ml_serialise.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity::statehelp {

// The serialise tree's node types these states save under.
inline constexpr uint32_t kNodeVec = 1014;                     // mlVec
inline constexpr uint32_t kNodeButtonTransition = 0xFFFFA036u;  // supportPinataActorStateButtonTransition_s (-24522)
inline constexpr uint32_t kNodeStand = 0xFFFFA038u;             // supportPinataActorStateStand_s (-24520)
inline constexpr uint32_t kNodeWalk = 0xFFFFA037u;              // supportPinataActorStateWalk_s (-24521)
inline constexpr uint32_t kNodeLocation = 0xFFFFA03Bu;          // supportPinataActorStateLocation_s (-24517)

// The pinata body flags these states set (a byte each, pinataactorBodyInst_s.flags, their guest offset less 0x410).
inline constexpr uint32_t kFlagPerching = 5;        // +0x415
inline constexpr uint32_t kFlagHidden = 11;         // +0x41B
inline constexpr uint32_t kFlagHovering = 22;       // +0x426
inline constexpr uint32_t kFlagOnPath = 52;         // +0x444
inline constexpr uint32_t kFlagSquashed = 62;       // +0x44E
inline constexpr uint32_t kFlagKnockedBack = 63;    // +0x44F
inline constexpr uint32_t kFlagConcentrating = 110;  // +0x47E
inline constexpr uint32_t kFlagParalysed = 131;     // +0x493
inline constexpr uint32_t kFlagInCutscene = 144;    // +0x4A0

// The body states a stand transition leads to: the swimming stand (48) while the body is under water, else the stand
// (106); and the state a remote copy waits in (106).
inline constexpr uint32_t kStateIdSwimStand = 48;
inline constexpr uint32_t kStateIdStand = 106;

// supportPinataActorStateTransition_e (retail numbers) the states name.
inline constexpr uint32_t kTransitionStand = 98;
inline constexpr uint32_t kTransitionStandQuick = 99;
inline constexpr uint32_t kTransitionNotTaken = 125;  // a transition message's answer: the state does not take it
inline constexpr uint32_t kTransitionHostOnly = 127;  // a transition message's answer: only the host takes it

// The four look at disable reasons of a body.
inline constexpr uint32_t kLookAtReasons = actor::kBodyLookAtReasons;

// strncpy_s(dst, size, src, count) with count one less than size, as every caller passes it: as much of src as fits
// with its terminator.
inline void CopyLabel(char* dst, uint32_t size, const char* src) {
  if (dst == src) {
    return;
  }
  uint32_t length = 0;
  while (length + 1 < size && src[length] != '\0') {
    ++length;
  }
  std::memcpy(dst, src, length);
  dst[length] = '\0';
}

// sprintf_s(out, size, "%s%s", label, suffix): an anim name made of a label and a suffix.
inline void MakeAnimName(char* out, uint32_t size, const char* label, const char* suffix) {
  std::snprintf(out, size, "%s%s", label, suffix);
}

// The frame's time step of an avatar (its _timer.secs).
inline float TimeStep(const avatar::avatarInst_s* avatar) {
  return avatar->_timer.secs;
}

// _actorStateInstPreAnim, inlined: the state's clock advanced by the frame's time step.
inline void AdvanceClock(actor::actorStateInst_s* state) {
  const float time = state->time;
  state->time = TimeStep(state->body->actor) + time;
}

using avatar::IsLocal;

// The four look at disable counts of a body moved by delta (actorBodyLookAtDisable or Enable with every reason,
// inlined).
inline void AddLookAtDisables(actor::actorBodyInst_s* body, uint8_t delta) {
  for (uint32_t i = 0; i < kLookAtReasons; ++i) {
    body->_lookAt.disabled[i] = static_cast<uint8_t>(body->_lookAt.disabled[i] + delta);
  }
}

// Both sticks' translation modes set (actorBodyInputSetBothStickTranslationModes, inlined).
inline void SetBothStickTranslationModes(actor::actorBodyInst_s* body, uint8_t mode) {
  body->_input.mainStickTranslationMode = mode;
  body->_input.subStickTranslationMode = mode;
}

// The hit resolver turned off once more (actorBodyHitDisableHitResolver, inlined).
inline void DisableHitResolver(actor::actorBodyInst_s* body) {
  ++body->_hit.hitResolverDisabled;
}

// pinataactorBodyNetSyncConstructState, inlined: the body's net sync state cleared.
inline void NetSyncConstructState(entityBodyPinataInst_s* body) {
  body->pinataBody._netsync.isStateTransitionSet = 0;
}

// The group of the body's target group handle (its object, +4 of the handle), null without either.
inline scene::scenePinataTargetGroupUnit_s* TargetGroupOf(const entityBodyPinataInst_s* body) {
  const ds::dsHandleUnit_s* handle = body->targetGroup;
  if (handle == nullptr) {
    return nullptr;
  }
  return static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get());
}

// The body's target group's disable mask bits set or cleared (the accessory model, squash and trick bits of the
// stage 1 names, and the hidden state's bit).
inline void SetTargetGroupDisableBits(entityBodyPinataInst_s* body, uint8_t bits, bool set) {
  scene::scenePinataTargetGroupUnit_s* group = TargetGroupOf(body);
  if (group == nullptr) {
    return;
  }
  group->disableMask = static_cast<uint8_t>(set ? (group->disableMask | bits) : (group->disableMask & ~bits));
}

// The state a stand transition leads to (the swimming stand under water), or for any other transition none on the
// owning box and the stand on a remote copy.
inline uint32_t StateAfterExit(const actor::actorBodyInst_s* body, int32_t transition) {
  if (transition >= static_cast<int32_t>(kTransitionStand) && transition <= static_cast<int32_t>(kTransitionStandQuick)) {
    return body->_hit.water.isUnderWater != 0 ? kStateIdSwimStand : kStateIdStand;
  }
  return IsLocal(body->actor) ? 0u : kStateIdStand;
}

// A state's transition message (objMsg_e 484) as the payload it carries.
inline entityMsgStateTransition_s* AsTransitionMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<entityMsgStateTransition_s*>(msg);
}

// The actor's stats (the juice's stats unit's data) as the actor stats they are, null without a unit.
inline const stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  const stats::statsManagerUnit_s* unit = pinataactor::PinataActorOf(actor)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(unit->common.get()) : nullptr;
}

using pinatajuice::JuiceOf;

// The juice's flags (its runtime's hasFlagsTo, +0x21C): bit 1 the actor may fly; and its paddle trick flag.
inline constexpr uint32_t kJuiceFlagCanFly = 0x2;
inline constexpr uint32_t kJuiceFlagPaddleTricks = 0x200;

}  // namespace detip::native::entity::statehelp
