#pragma once

// entity body pinata animal, native: what the native animal body files share: the ways from the animal body to its
// actor, juice and stats, the tags and messages they test, the timer step the original inlines, the model switch
// write glModelSetSwitch inlines, and the serialise steps their _Serialise functions repeat.
//
// The animal body files call the native avatar, scene and serialise modules directly. The shared entity and actor
// helpers (game/entity/entity_support.h, game/actor/actor_support.h, game/pinataactor/pinataactor_support.h) bring in
// the actor and pinata actor pending headers, whose stand ins for the avatar and scene functions and structures clash
// with the native ones, so the few helpers the files need from them are kept here on the native types.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/part_offset.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_pending.h"
#include "game/entity/entity_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::animal {

namespace fpu = ml::fpu;

// supportPinataTag_e of the animals the body treats on their own.
inline constexpr int32_t kTagChameleon = 29;  // the dinosaur colours (its own texture clean up)
inline constexpr int32_t kTagDragon = 32;
inline constexpr int32_t kTagManed = 69;      // the only animal with a colour cycle

// avatarPinata_s.tagClass: where a pinata lives (the stage 1 files call it the actor's mode).
inline constexpr uint32_t kTagClassWild = 0;
inline constexpr uint32_t kTagClassResident = 2;
inline constexpr uint32_t kTagClassPaving = 24;  // a paving slab, which keeps a lit count

// The pinata body's flag bytes the animal files name (their guest offset less 0x410).
inline constexpr uint32_t kFlagOnPath = 5;
inline constexpr uint32_t kFlagSick = 10;
inline constexpr uint32_t kFlagResident = 13;        // pinataactor's: it takes the lifecycle, pays a helper's hit, takes cheers
inline constexpr uint32_t kFlagFed = 15;
inline constexpr uint32_t kFlagAngry = 23;
inline constexpr uint32_t kFlagDizzy = 35;
inline constexpr uint32_t kFlagShowIcon = 52;        // also "swimming" to the stage 1 files
inline constexpr uint32_t kFlagMayInteract = 53;
inline constexpr uint32_t kFlagMood = 54;
inline constexpr uint32_t kFlagNearPoint = 75;
inline constexpr uint32_t kFlagNotified = 76;
inline constexpr uint32_t kFlagWantResident = 80;    // pinataactor's kFlagWantResident
inline constexpr uint32_t kFlagLikes = 90;
inline constexpr uint32_t kFlag93 = 93;
inline constexpr uint32_t kFlagAggressive = 98;
inline constexpr uint32_t kFlagHome = 99;            // the garden region 3 (home)
inline constexpr uint32_t kFlagHelperPaid = 102;
inline constexpr uint32_t kFlag109 = 109;
inline constexpr uint32_t kFlagImpactLocked = 116;
inline constexpr uint32_t kFlag131 = 131;
inline constexpr uint32_t kFlag132 = 132;
inline constexpr uint32_t kFlag133 = 133;
inline constexpr uint32_t kFlag142 = 142;

// The actor's own part of an actor (guest +0x960, after the avatar's) and the pinata actor's (guest +0xAA0, after the
// actor's), as actor::ActorOf and pinataactor::PinataActorOf find them.
inline uint32_t ActorPartOffset() {
  static const uint32_t offset = [] {
    obj::objSizeInfo_s sizes{};
    avatar::avatar_meGetSize(&sizes);
    return PartOffset<actor::actorInst_s>(sizes.instance);
  }();
  return offset;
}

inline actor::actorInst_s* ActorPart(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

inline pinataactor::pinataactorInst_s* PinataActorPart(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(ActorPartOffset() + static_cast<uint32_t>(sizeof(actor::actorInst_s)));
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

using avatar::AsObj;
using obj::SendMsg;

using avatar::SendMsg;

template <typename Msg>
inline Msg* AsMsg(obj::objMsg_s* msg) {
  return reinterpret_cast<Msg*>(msg);
}

using avatar::IsLocal;
using ml::RandomUnit;

using asset::IsAid;

// A class's own function table and whether its ClassFuncInit has filled it (actor::ClassFuncTable).
template <typename Funcs>
struct ClassFuncTable {
  Funcs* funcs;
  bool ready;
};

// The serialise steps (as game/actor/actor_body/actor_body_support.h has them). The structure type id of an
// unregistered sub structure:
inline constexpr uint32_t kNodeSubStructure = 19;

// The structure's size, unless it already has one: the native size of what is being serialised.
template <typename T>
void SetSize(serialise::serialiseStream_s* stream) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(T)));
}

// A member structure of nodeType between a begin and an end, through its own serialiser (whose result is not kept). A
// failed begin or end clears the member on a read and fails the stream.
template <typename T>
void SerialiseMember(serialise::serialiseStream_s* stream, T* member, const char* name, uint32_t nodeType, uint32_t registerPointer, int32_t (*serialiser)(serialise::serialiseStream_s*, T*)) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, nodeType, registerPointer) != 0) {
    serialiser(stream, member);
    if (serialiseStreamRW_EndStructureX2(stream) != 0) {
      return;
    }
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A sub structure (node type 19, not registered) whose end is not checked: only a failed begin fails it.
template <typename T, typename Body>
void SerialiseSubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, Body body) {
  using namespace serialise;
  if (serialiseStreamRW_BeginStructureX(stream, member, name, kNodeSubStructure, 0) != 0) {
    body();
    serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialiseStreamRW_Failed(stream, member, static_cast<uint32_t>(sizeof(T)));
}

// A body as the animal body it is, and the parts of an animal body.
inline entityBodyPinataAnimalInst_s* AnimalOf(actor::actorBodyInst_s* body) {
  return EntityAnimalBodyOf(body);
}

inline actor::actorBodyInst_s* ActorBody(entityBodyPinataAnimalInst_s* body) {
  return &body->pinataBody.pinataBody.actorBody;
}

inline avatar::avatarInst_s* Actor(const entityBodyPinataAnimalInst_s* body) {
  return body->pinataBody.pinataBody.actorBody.actor;
}

inline uint8_t* Flags(entityBodyPinataAnimalInst_s* body) {
  return body->pinataBody.pinataBody.flags;
}

// The animal body an actor has (its actor part's body, +0x970), null for none.
inline entityBodyPinataAnimalInst_s* BodyOfActor(avatar::avatarInst_s* actor) {
  return EntityAnimalBodyOf(ActorPart(actor)->body.get());
}

using pinatajuice::JuiceOf;

inline stats::statsCommon_s* StatsOfJuice(pinatajuice::pinatajuiceInst_s* juice) {
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

inline stats::statsCommon_s* JuiceStats(avatar::avatarInst_s* avatar) {
  return StatsOfJuice(JuiceOf(avatar));
}

// The stats data of the pinata actor's own juice (its stats unit, guest actor +0xAD0; the stage 1 files call it the
// actor's parameters or its farm), null without a unit.
inline stats::statsCommon_s* OwnStats(avatar::avatarInst_s* actor) {
  return StatsOfJuice(&PinataActorPart(actor)->juice);
}

// The scene's pinata workspace (+0x4A00 of the scene).
inline scene::sceneMainPinataWorkspace_s* PinataOf(app::appScene_s* scene) {
  return scene->game;
}

// The scene's tick (the pinata workspace's scene, its timer's elapsed ticks, guest +0xC38).
inline uint32_t SceneTick(avatar::avatarInst_s* actor) {
  return PinataOf(actor->scene)->flagsScene->timer.elapsedTicks;
}

// The requirement an animal must meet to interact (requirementsManagerUnit_s.requirements, guest +44).
inline constexpr uint32_t kRequirementInteraction = 11;

// Whether a float field is set, as the original tests it: by its bits (so -0.0 counts).
inline bool IsSet(float value) {
  return std::bit_cast<uint32_t>(value) != 0;
}

// A timer run down by the avatar's step, never below 0 (the original's fsel): the new value.
inline float RunDown(float& timer, const avatar::avatarInst_s* clock) {
  const float left = timer - clock->_timer.secs;
  timer = std::max(left, 0.0f);
  return timer;
}

// A model switch (two bits of the model's switch bytes) set to value, as glModelSetSwitch inlines it.
inline void SetModelSwitch(model::modelInst_s* model, uint32_t index, uint32_t value) {
  const uint32_t bit = (index & 0xFFu) << 1;
  uint8_t& states = gl::glModelGetSwitchStates(model)[bit >> 3];
  const uint32_t shift = bit & 7u;
  states = static_cast<uint8_t>((states & ~(3u << shift)) | ((value & 0xFFu) << shift));
}

// Whether this box may send a live message about the actor: no session, an idle one, or one it hosts (the session of
// key 0 and its word at +484).
inline bool SessionLetsSend() {
  const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0u);
  return session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0;
}

// The messages the animal body files send and take with a payload (objMsg_e; names proposed).

// 490: a spade's impact, or what scared the animal: where, the avatar it came from (null from a spade), whether the
// body's fed flag stays, and a time (the knock back's speed when a spade sends it).
struct entityMsgSpadeImpact_s {
  obj::objMsg_s msg;
  ml::mlVec position;                // +0x04
  Ptr<avatar::avatarInst_s> scarer;  // +0x10
  uint32_t keep;                     // +0x14
  float time;                        // +0x18
};

// 618: a digger hit, sent to every scene controller and the ui: the actor, the impact kind, the player and the cursor.
struct entityMsgDiggerHit_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> actor;    // +0x04
  uint32_t kind;                      // +0x08
  uint8_t player;                     // +0x0C
  uint8_t unknown_0D[3];
  Ptr<cursor::cursorInst_s> cursor;   // +0x10
};

// An avatar (+4) and a word (+8): 327, an avatar becoming a fit target or not.
struct entityMsgAvatarFlag_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t flag;
};

// A float asked for or given (+4), with a word after it (+8).
struct entityMsgFloat_s {
  obj::objMsg_s msg;
  float value;
  uint32_t flag;
};

// A message initialised with its id, as the original's frame copies are.
template <typename Msg>
inline Msg MakeMsg(uint32_t id) {
  Msg msg{};
  msg.msg.id = id;
  return msg;
}

}  // namespace detip::native::entity::animal
