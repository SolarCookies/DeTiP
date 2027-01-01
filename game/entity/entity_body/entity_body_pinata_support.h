#pragma once

// entity body pinata, native: what the native pinata body files share (stage 1 game/entity/entity_body/
// entity_body_pinata*.cpp): the parts of the actor and its juice they reach, the pest test the original inlines, the
// timers that run down by the frame's step, the path stack's newest entry and the serialise steps.
//
// The actor's and pinata actor's own parts are found here as game/actor/actor_support.h and
// game/pinataactor/pinataactor_support.h find them: those headers bring in the actor's pending headers, whose
// declarations of some avatar functions no longer match game/avatar/avatar.h, which these files call.

#include <algorithm>
#include <cstdint>

#include "core/part_offset.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pinata_pending.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::bodypinata {

namespace fpu = ml::fpu;

// The value an event or override asks for when it wants the event's own value.
inline constexpr int32_t kOwnValue = 32000;

// pinataactorInst_s.mode values the body tests (the avatar's _pinata.tagClass, guest +0x88).
inline constexpr uint32_t kActorModeWild = 0;
inline constexpr uint32_t kActorModeResident = 2;

// The structure type of an unregistered sub structure.
inline constexpr uint32_t kNodeStructure = 19;
inline constexpr uint32_t kNodeVec = 1014;  // mlVec

// The structure's size, unless it already has one: the native size of what is being serialised.
template <typename T>
void SetSize(serialise::serialiseStream_s* stream) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(T)));
}

// A member structure of nodeType between a begin and an end, `body` in between (run only when the begin succeeds). A
// failed begin or end clears the member on a read and fails the stream.
template <typename T, typename Body>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    body();
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A member structure through its own serialiser, whose result is not kept.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  SerialiseMember(stream, member, name, nodeType, registerPointer, [&] { serialise(stream, member); });
}

// A sub structure (node type 19, not registered) whose end is not checked: only a failed begin fails it, clearing
// `size` bytes from `member` on a read.
template <typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, void* member, uint32_t size, const char* name, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, kNodeStructure, 0) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, size);
}

// The actor's own part of an actor (guest +0x960, after the avatar part avatar_meGetSize reports), and the pinata
// actor's own part (guest +0xAA0, after the actor's).
inline uint32_t ActorPartOffset() {
  static const uint32_t offset = [] {
    obj::objSizeInfo_s sizes{};
    avatar::avatar_meGetSize(&sizes);
    return PartOffset<actor::actorInst_s>(sizes.instance);
  }();
  return offset;
}

inline actor::actorInst_s* ActorPartOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

inline pinataactor::pinataactorInst_s* PinataActorPartOf(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(ActorPartOffset() + static_cast<uint32_t>(sizeof(actor::actorInst_s)));
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// The actor's body as the pinata body it is in the game.
inline entityBodyPinataInst_s* BodyOfActor(avatar::avatarInst_s* actor) {
  return EntityPinataBodyOf(ActorPartOf(actor)->body.get());
}

using avatar::AsObj;
using avatar::IsLocal;

// The actor a pinata body belongs to.
inline avatar::avatarInst_s* ActorOf(const entityBodyPinataInst_s* body) {
  return body->pinataBody.actorBody.actor;
}

using pinatajuice::JuiceOf;

// The stats data of the avatar's juice (its stats unit's data), null without a juice, a unit or data.
inline stats::statsCommon_s* JuiceStats(const avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice == nullptr) {
    return nullptr;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// The stats data of the pinata actor's own juice (guest actor +0xAD0, its unit's data), null without a unit. The callers
// use it as the actor's stats (statsActor_s, whose common part comes first).
inline stats::statsActorCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = PinataActorPartOf(actor)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsActorCommon_s>(unit->common.get()) : nullptr;
}

// The avatar's pinata tag (_pinata.tag, guest +0x84) and its pinata mode (_pinata.tagClass, guest +0x88: the actor's
// mode, 2 for a garden resident, 42 for a toy).
inline int32_t TagOf(const avatar::avatarInst_s* avatar) {
  return avatar->_pinata.tag;
}

inline int32_t ModeOf(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// The frame's time step (the avatar's _timer.secs, guest +0x7C).
inline float TimeStep(const avatar::avatarInst_s* avatar) {
  return avatar->_timer.secs;
}

// A timer run down by the actor's time step, kept at 0 (fsel), and its new value.
inline float RunDown(float& timer, const avatar::avatarInst_s* avatar) {
  const float left = timer - TimeStep(avatar);
  const float now = std::max(left, 0.0f);
  timer = now;
  return now;
}

// supportPinataTagIsPest, as the pinata body inlines it: an unclassified tag whose shortest name has "pest" in it.
bool IsPestTag(int32_t tag);

// A body flag byte (the pinata body's flag bytes from +0x410, by the flag's number).
inline uint8_t& Flag(entityBodyPinataInst_s* body, uint32_t flag) {
  return body->pinataBody.flags[flag];
}

// The body's newest path entry (entityBodyPinataPathGetCurrent, inlined), null when its path stack is empty.
inline entityBodyPinataPath_s* LastPath(entityBodyPinataInst_s* body) {
  ds::dsList2_s& paths = body->pathList;
  if (paths.top == paths.base) {
    return nullptr;
  }
  return reinterpret_cast<entityBodyPinataPath_s*>(paths.top.get() - paths.blockSize);
}

using obj::SendMsg;
using avatar::SendMsg;

using ml::RandomUnit;

}  // namespace detip::native::entity::bodypinata
