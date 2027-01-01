// scene_pinata_search_actor, native: the actor searches: who can fight, and the best value among them.

#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The relations that keep two avatars from fighting.
constexpr uint32_t kRelationFriend = 1;
constexpr uint32_t kRelationMate = 3;

constexpr float kNoBest = -1.0f;   // 0x820F5ABC
constexpr float kNoRadius = 0.0f;  // 0x8215C724: meFindClose searches without a radius

}  // namespace

// sceneSearchPinataActorFindBestValueWhoCanFight(scene, actor, pos, tagClass, unused, unused, flags): of the avatars
// of the class near pos that can fight (meFindClose with meIsCanFightCallback), the one whose value per point of fight
// ability is highest, or null.
avatar::avatarInst_s* sceneSearchPinataActorFindBestValueWhoCanFight(app::appScene_s* scene, avatar::avatarInst_s* actor, const ml::mlVec* pos, int32_t tagClass, [[maybe_unused]] uint32_t unused4, [[maybe_unused]] uint32_t unused5, const scenePinataSearchFlags_s* flags) {
  const int32_t classMatch = tagClass;
  const int32_t tagMatch = kScenePinataTagAny;
  float best = kNoBest;
  ds::dsList2_s found;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  uint32_t sameKind = 0;
  scenePinataSearchMatchFunc matcher = nullptr;
  const void* matchData = nullptr;
  if (classMatch != kScenePinataClassAny) {
    sameKind = scenePinataClassType(classMatch) == 1 ? 1u : 0u;
    matcher = meMatchPinataClass;
    matchData = &classMatch;
  } else if (tagMatch != kScenePinataTagAny) {
    // Retail quirk: the tag is always 1 here, so this branch never runs; it is kept as the original has it.
    sameKind = scenePinataClassType(support::supportPinataTagClassify(tagMatch)) == 1 ? 1u : 0u;
    matcher = meMatchPinataTag;
    matchData = &tagMatch;
  }
  meFindClose(scene, actor, pos, sameKind, matcher, matchData, flags, 0, kNoRadius, nullptr, 1, meIsCanFightCallback, actor, &found);
  avatar::avatarInst_s* bestAvatar = nullptr;
  const auto* const end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(found.top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(found.base.get()); entry < end; ++entry) {
    avatar::avatarInst_s* const candidate = *entry;
    const float ability = static_cast<float>(support::supportPinataFightGetFightAbility(scene, candidate));
    const int32_t value = support::supportPinataMsg_Send_CalculateValue(candidate, 0, 0);
    const float ratio = static_cast<float>(value) / ability;
    if (ratio > best) {
      best = ratio;
      bestAvatar = candidate;
    }
  }
  // dsList2Destruct, inlined (the list is a local, so its fields are left as they were).
  ds::dsList2Destruct(&found);
  return bestAvatar;
}
DETIP_NATIVE(sub_825452B8, sceneSearchPinataActorFindBestValueWhoCanFight);

// meIsCanFightCallback(avatar, candidate): whether the candidate is free for an interaction, can fight, and is neither
// a friend nor a mate of the avatar (the first of the avatar's juice relations naming it decides).
int32_t meIsCanFightCallback(void* context, avatar::avatarInst_s* candidate) {
  const auto* const avatar = static_cast<const avatar::avatarInst_s*>(context);
  int32_t canFight = support::supportPinataActorIsAvailableToFight(candidate) != 0 ? 1 : 0;
  const ds::dsList_s* const relations = avatar::avatarInstGetJuice(avatar)->juiceRelations.units;
  const uint8_t* const end = relations->top;
  for (const uint8_t* entry = relations->base; entry < end; entry += relations->blockSize) {
    const auto* const unit = reinterpret_cast<const pinatajuice::pinatajuiceRelationsUnit_s*>(entry);
    if (unit->relative.get() == candidate || unit->owner.get() == candidate) {
      if (unit->type == kRelationFriend || unit->type == kRelationMate) {
        canFight = 0;
      }
      break;
    }
  }
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(candidate) == 0) {
    return 0;
  }
  return canFight;
}
DETIP_NATIVE(sub_825454A8, meIsCanFightCallback);

}  // namespace detip::native::scene
