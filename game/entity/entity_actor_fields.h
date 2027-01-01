#pragma once

// entity_actor_fields, native only: the fields of an actor's strategy and body that the plant and flower head classes
// read and write in place on the guest (the actor part's strategy at +0x968 and body at +0x970). The original reads
// each inline, so none is marked.

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity {

// The strategy the actor runs (its actor strategy's strategyId, +0x74).
int32_t entityActorGetStrategyId(const avatar::avatarInst_s* actor);

// The actor's pinata body flag byte `flag` (the body's flags from +0x410).
uint8_t entityActorGetBodyFlag(avatar::avatarInst_s* actor, uint32_t flag);

// The actor's body flag that it wants to be resident (the pinata body's flag 80, +0x460), null without a body.
const uint8_t* entityActorGetWantResident(avatar::avatarInst_s* actor);

// Whether the actor may mate (its pinata actor part's canMate, +0xE30).
uint32_t entityActorGetCanMate(const avatar::avatarInst_s* actor);

// A bluebottle burnt by a fire weed: its evolve type set to the burnt one (15) and the evolve strategy (1093) made the
// one its selector tries first.
void entityActorQueueBurntEvolve(avatar::avatarInst_s* actor);

}  // namespace detip::native::entity
