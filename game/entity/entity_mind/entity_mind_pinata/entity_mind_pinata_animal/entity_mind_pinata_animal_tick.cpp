// entity mind pinata animal tick, native (stage 1 game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/
// entity_mind_pinata_animal_tick.cpp): the animal mind's tick: its mood, the surfaces it walks onto, its ignored
// avatars, the actor mind's tick, its trap and its gates.

#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_tick.h"

#include "core/native.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_gates.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_pathignore.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_support.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_trapped.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_astar.h"

namespace detip::native::entity {

namespace {

// The moods (supportActorMindMood).
constexpr int32_t kMoodHappy = 65;
constexpr int32_t kMoodNeutral = 68;
constexpr int32_t kMoodSquashed = 69;

// The actor body's flag bits: byte 4, bit 4 (0x10), the body is squashed.
constexpr uint32_t kFlagBitsByteSquashed = 4;
constexpr uint8_t kFlagBitSquashed = 0x10;

// The null tag, and the class of no tag.
constexpr int32_t kTagNull = 1;
constexpr int32_t kTagClassNull = 46;

// The requirement event a surface contact is remembered as.
constexpr int32_t kRequirementsEventSurfaceContact = 10;

// meCheckForSurfaceContactChange(mind): stepping onto a surface of another tag (not the null tag) that the actor has a
// requirement set for (pinataactorGetRequirementSetLookup, inlined: a byte per surface tag of the class from the pinata
// actor's +0xF30, which the original does not bound) is remembered as a surface contact.
void meCheckForSurfaceContactChange(entityMindPinataAnimalInst_s* mind) {
  ml::mlVec position;
  avatar::avatarInst_s* const actor = AnimalActor(mind);
  app::appScene_s* const scene = actor->scene;
  avatar::avatarPosGet(actor, &position);
  const uint32_t previous = mind->previousSurface;
  const uint32_t type = scene::sceneAStarGetSurfaceTypeAtPosition(&scene->aStar, &position);
  const int32_t tag = support::supportPinataSurfaceGetTagFromType(type & 0xFFu);
  if (support::supportPinataSurfaceGetTagFromType(previous) == tag || tag == kTagNull) {
    return;
  }
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  const int32_t first = tagClass == kTagClassNull ? 1 : support::supportPinataTagClassFirstTag(tagClass);
  const uint32_t index = static_cast<uint32_t>(tag - first - 1) & 0xFFFFu;
  const uint8_t set = PinataActorPart(actor)->requirementEventCounts[index];
  if (set == 0) {
    return;
  }
  requirements::requirementsMemoryAdd(JuiceOf(actor)->memoryRequirements, kRequirementsEventSurfaceContact, tag, 0, 0, 1, 0, 0, set, 1);
}
DETIP_NATIVE(sub_82399830, meCheckForSurfaceContactChange);

}  // namespace

// _entityMindPinataAnimalTick(mind, pad): the mood (happy, squashed or neutral: supportActorMindMoodUpdate, inlined),
// the surface contact, the ignored avatars around the actor mind's tick, the previous surface (the one the body's
// surface override names while it runs, else the one under the body), the trap and the gates.
void _entityMindPinataAnimalTick(actor::actorMindInst_s* mind, pad::padInfo_s* pad) {
  entityMindPinataAnimalInst_s* const animal = EntityAnimalMindOf(mind);
  const actor::actorBodyInst_s* const body = ActorPart(mind->actor)->body;
  int32_t mood = kMoodHappy;
  if (!(mind->_mood.rageTimer > 0.0f)) {
    mood = (body->_flag.bitArray.base[kFlagBitsByteSquashed] & kFlagBitSquashed) != 0 ? kMoodSquashed : kMoodNeutral;
  }
  mind->_mood.id = mood;
  meCheckForSurfaceContactChange(animal);
  entityMindPinataAnimalPathIgnorePreTick(animal);
  actor::_actorMindTick(mind, pad);
  entityMindPinataAnimalPathIgnorePostTick(animal);
  // entityMindPinataAnimalInstUpdatePreviousSurface, inlined
  const actor::actorBodyInst_s* const current = ActorPart(mind->actor)->body;
  animal->previousSurface = current->_surface.override.counter != 0 ? current->_surface.override.type : current->_surface.type;
  entityMindPinataAnimalTrappedTick(animal);
  entityMindPinataAnimalGatesTick(animal);
}
DETIP_NATIVE(sub_82399760, _entityMindPinataAnimalTick);

}  // namespace detip::native::entity
