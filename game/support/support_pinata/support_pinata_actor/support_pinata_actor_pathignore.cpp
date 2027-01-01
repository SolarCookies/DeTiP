// support_pinata_actor_pathignore, native: the avatars a pinata's path may ignore because it can break through them.

#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_partition_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

// The classes the search matches (0x820D5FFC): no attribute, location flag 4, nothing ignored.
constexpr scene::scenePinataSearchFlags_s kBreakThroughFlags = {0, 4, 0};

// The garden state's slot bits the search runs in (the low three bits of the state word against the actor's tick slot).
constexpr uint32_t kStateSlotMask = 7;

// The extra test the search gives meFindClose (sub_82546668, scenePinataSearchItemTestCandidate): its context is the
// word holding the searching actor, read as the object at the start of a partition instance.
int32_t TestCanBreakThrough(void* context, avatar::avatarInst_s* candidate) {
  return scene::scenePinataSearchItemTestCandidate(static_cast<scene::scenePartitionInst_s*>(context), candidate);
}

}  // namespace

// supportPinataActorPathIgnoreAddAllCanBreakThrough(actor, range, refresh): every avatar near the actor that it can
// break through and that affects the A* graph added to its mind's path ignore list. The search runs again unless it
// already ran and the garden state's slot is not the actor's; with refresh it searches with range 0 (no limit).
void supportPinataActorPathIgnoreAddAllCanBreakThrough(avatar::avatarInst_s* actor, float range, uint32_t refresh) {
  pinataactor::pinataactorInst_s* pinata = PinataActor(actor);
  entity::entityMindPinataAnimalInst_s* mind = AnimalMind(Mind(actor));
  bool search = true;
  if (pinata->rampageHits != 0) {
    const uint32_t state = scene::scenePinataGetSceneElapsedTicks(app::appSceneGetPinata(actor->scene));
    search = ((state ^ pinata->tickSlot) & kStateSlotMask) == 0;
  }
  if (search) {
    if (refresh != 0) {
      range = 0.0f;
    }
    ds::dsList2_s& results = pinata->ignoreList;
    scene::scenePartitionInst_s searcher{};
    searcher.object = actor;
    const uint32_t anyClassType = 0;
    results.top = results.base;
    results.listSize = 0;
    scene::meFindClose(actor->scene, actor, nullptr, 0, scene::meMatchPinataClassType, &anyClassType, &kBreakThroughFlags, 0, range, nullptr, 1, TestCanBreakThrough, &searcher, &results);
    pinata->rampageHits = 1;
  }
  const auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(pinata->ignoreList.top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(pinata->ignoreList.base.get()); entry < end; ++entry) {
    avatar::avatarInst_s* avatar = *entry;
    const pinatajuice::pinatajuiceInst_s* juice = Juice(avatar);
    if (juice == nullptr || juice->isAffectingAStar == 0) {
      continue;
    }
    auto* block = static_cast<entity::entityMindPinataAnimalPathIgnoreEntry_s*>(ds::dsList2Insert(&mind->_pathIgnore.list));
    block->avatar = avatar;
    block->extraCostCount = 0;
  }
}
DETIP_NATIVE(sub_82552428, supportPinataActorPathIgnoreAddAllCanBreakThrough);

}  // namespace detip::native::support
