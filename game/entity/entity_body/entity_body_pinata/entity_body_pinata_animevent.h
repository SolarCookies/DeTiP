#pragma once

// entity_body_pinata_animevent, native: the functions of entity_body_pinata_animevent.cpp, and the anim event records
// the pinata body reads: the records of the anim events asset (game/anim/anim_event_types.h), each read through its
// type's structure.

#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/anim/anim_event_types.h"
#include "game/entity/entity_body_types.h"

namespace detip::native::entity {

// The sweet launch event (74): the sweets' tag names, the chance of the second, the model locator they leave from, their
// speed, how many and their spread.
using entityBodyPinataAnimEventLaunchSweet_s = anim::animEvent_Pinata_LaunchSweet_Structure_s;

uint32_t entityBodyPinataAnimEventMessage(entityBodyPinataInst_s* body, actor::actorAnimEventMsg_s* msg);
void pinataactorAccessoryCheckAchievement(avatar::avatarInst_s* actor);

// meFootStepGetBestMatch(actor, surface, cue) (sub_8255DA40): the footstep cue for the actor's tag on the surface tag;
// the competitor calls it too.
void meFootStepGetBestMatch(avatar::avatarInst_s* actor, int32_t surface, char* cue);

}  // namespace detip::native::entity
