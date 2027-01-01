#pragma once

// support_pinata_animal, native: what the native animal support files share (the animal, anim table, speech phrase,
// gossip, memory, queue, callout, accessory, create, cursor and cutscene files): the pinata actor's own part, its
// juice, body, mind and strategy as the entity objects they are, the stats units opened by tag, the global random
// seed stepped as the original inlines it, and the tag class tables a few files walk.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_animal_pending.h"
#include "game/tags/tags.h"

namespace detip::native::support::pinata_animal {

// The pinata actor's own part of an actor (guest +0xAA0), after the actor's part.
inline pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<pinataactor::pinataactorInst_s>(actor::ActorInstanceSize());
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// The pinata actor's own juice (guest +0xAA0). The original reaches its fields straight off the actor: the garden the
// requirements run on (+2728), the stats unit (+2768), the requirements unit (+2772) and the juice's avatar (+2780).
inline pinatajuice::pinatajuiceInst_s* ActorJuice(avatar::avatarInst_s* actor) {
  return &PinataActorOf(actor)->juice;
}

// The juice an avatar points at (_teamData, +120), null for none.
inline pinatajuice::pinatajuiceInst_s* AvatarJuice(const avatar::avatarInst_s* avatar) {
  return static_cast<pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(avatar->_teamData.get()));
}

// The actor's body, mind and strategy (+0x970, +0x96C, +0x968), as the actor parts and as the entity parts of a pinata
// animal.
inline actor::actorBodyInst_s* Body(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->body;
}

inline actor::actorMindInst_s* Mind(avatar::avatarInst_s* actor) {
  return actor::ActorOf(actor)->mind;
}

inline entity::entityBodyPinataInst_s* PinataBody(avatar::avatarInst_s* actor) {
  return entity::EntityPinataBodyOf(Body(actor));
}

inline entity::entityBodyPinataAnimalInst_s* AnimalBody(avatar::avatarInst_s* actor) {
  return entity::EntityAnimalBodyOf(Body(actor));
}

inline entity::entityMindPinataAnimalInst_s* AnimalMind(avatar::avatarInst_s* actor) {
  return entity::EntityAnimalMindOf(Mind(actor));
}

inline entity::entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* actor) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(actor)->strategy.get());
}

// A flag byte of a pinata body (one byte each from +1040), by its offset into the flags.
inline uint8_t& BodyFlag(actor::actorBodyInst_s* body, uint32_t flag) {
  return entity::EntityPinataBodyOf(body)->pinataBody.flags[flag];
}

// The pinata's class (_pinata.tagClass, +0x88), which the original reads as a signed word.
inline int32_t TagClassOf(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// The stats data of the actor's own juice, null without a stats unit.
inline stats::statsCommon_s* ActorStats(avatar::avatarInst_s* actor) {
  stats::statsManagerUnit_s* unit = ActorJuice(actor)->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// statsManagerOpen (meLoadStats) and the statsManagerClose the original inlines after it, a use count dropped.
inline stats::statsManagerUnit_s* StatsOpen(int32_t tag) {
  return stats::meLoadStats(tag);
}

inline void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

// A closed unit's data. Where the original reads it without a null check (it reads address 0), so does this.
inline stats::statsCommon_s* StatsData(stats::statsManagerUnit_s* unit) {
  return unit->common;
}

using ml::NextRandomSeed;
using ml::RandomUnit;

using live::IsClient;
using avatar::IsLocal;

// The model switch states (glModel_s +212): two bits per switch, four switches to a byte from the lowest bits up.
inline uint8_t& SwitchByte(model::modelInst_s* model, uint32_t id) {
  const uint32_t bit = (id << 1) & 0x1FEu;
  return gl::glModelGetSwitchStates(model)[bit >> 3];
}

inline uint32_t SwitchShift(uint32_t id) {
  return ((id << 1) & 0x1FEu) & 7u;
}

// A switch's state.
inline uint32_t SwitchGet(model::modelInst_s* model, uint32_t id) {
  return (static_cast<uint32_t>(SwitchByte(model, id)) >> SwitchShift(id)) & 3u;
}

// A switch's state set. The value is shifted in whole (a byte), so bits above its two leak into the next switch, as in
// the original.
inline void SwitchSet(model::modelInst_s* model, uint32_t id, uint32_t value) {
  uint8_t& states = SwitchByte(model, id);
  const uint32_t shift = SwitchShift(id);
  states = static_cast<uint8_t>((static_cast<uint32_t>(states) & ~(3u << shift)) | ((value & 0xFFu) << shift));
}

// The class of no tag, and the first and last tag of a class (the guest tables at 0x820D3538 and 0x820D3628): the
// class none counts as the range 1 to 1.
inline constexpr int32_t kNoneClass = 46;
inline constexpr int32_t kNullTag = 1;

inline uint32_t ClassFirstTag(int32_t tagClass) {
  return tagClass == kNoneClass ? 1u : static_cast<uint32_t>(supportPinataTagClassFirstTag(tagClass));
}

inline uint32_t ClassLastTag(int32_t tagClass) {
  return tagClass == kNoneClass ? 1u : static_cast<uint32_t>(supportPinataTagClassLastTag(tagClass));
}

// A 16 bit index or count the anim table code builds as (value + 0xFFFF) & 0xFFFF: value less one, wrapped.
inline uint32_t Index16(uint32_t value) {
  return (value + 0xFFFFu) & 0xFFFFu;
}

// The slots a class's anim table group has: one for each tag of the game in the class, then one for each mod tag.
inline uint32_t ClassSlotCount(int32_t tagClass) {
  return Index16(ClassLastTag(tagClass) - ClassFirstTag(tagClass)) + static_cast<uint32_t>(tags::ClassModTags(tagClass).size());
}

// A tag's slot in its class's group: its place among the class's tags. The original takes the class's first tag from
// the tag, which for a mod tag (2,261 and up) is a slot far past the group's.
inline uint32_t ClassSlotOf(int32_t tag) {
  if (tag >= tags::kFirstModTag) {
    return static_cast<uint32_t>(tags::Info(tag).place);
  }
  return Index16(static_cast<uint32_t>(tag) - ClassFirstTag(supportPinataTagClassify(tag)));
}

// The search a home or ability search hands meFindClose: a class to match, or a tag when the class is none. The
// matcher and its value as the original picks them inline (meMatchPinataClass for a class, meMatchPinataTag for a
// tag), and whether the class is matched exactly (its type is 1).
struct ClassOrTagMatch {
  scene::scenePinataSearchMatchFunc match = nullptr;
  const void* value = nullptr;
  uint32_t exact = 0;
};

inline ClassOrTagMatch MatchClassOrTag(const int32_t* tagClass, const int32_t* tag) {
  ClassOrTagMatch result;
  if (*tagClass != kNoneClass) {
    result.value = tagClass;
    result.match = scene::meMatchPinataClass;
    result.exact = supportPinataTagClassObjType(static_cast<uint32_t>(*tagClass)) == 1 ? 1u : 0u;
    return result;
  }
  if (*tag != kNullTag) {
    const int32_t classOfTag = supportPinataTagClassify(*tag);
    const int32_t type = classOfTag == kNoneClass ? 0 : supportPinataTagClassObjType(static_cast<uint32_t>(classOfTag));
    result.exact = type == 1 ? 1u : 0u;
    result.match = scene::meMatchPinataTag;
    result.value = tag;
  }
  return result;
}

}  // namespace detip::native::support::pinata_animal
