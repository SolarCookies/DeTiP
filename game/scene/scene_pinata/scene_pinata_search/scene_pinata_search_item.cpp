// scene_pinata_search_item, native: the ruffian searches for something to break: the small callbacks, and the two
// target searches (any target at random, and the most valuable one).

#include <cstdint>

#include "game/ds/ds_list2.h"
#include "game/entity/entity_body_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/variants/variant_traits.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

// The tag classes the ruffian callbacks tell apart: food (never targeted, attacked for its food source) and the two
// that are asked whether they can be attacked (message 352, the answer at +4).
constexpr int32_t kClassFood = 7;
constexpr int32_t kClassAskFirst = 17;
constexpr int32_t kClassAskSecond = 36;
constexpr uint32_t kMsgCanBeAttacked = 352;

struct AnswerMsg {
  obj::objMsg_s head;
  uint32_t answer;
};

// The search flags of the two target searches: the random one's own, and the default ones (0x820DA098: 0x800, 4, 0)
// the most valuable one adds 0x100000 to.
constexpr scenePinataSearchFlags_s kAnyTargetFlags = {0x80800, 4, 0};
constexpr scenePinataSearchFlags_s kDefaultSearchFlags = {0x800, 4, 0};
constexpr uint32_t kMostValuableExtraAttribute = 0x100000;

constexpr int32_t kClassAnimals = 0;
constexpr int32_t kAvatarListBlockSize = static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>));

// The story event a ruffian going for a produce sends (gameEventSendCharacterFromTable 383, line 128).
constexpr uint32_t kEventRuffianProduce = 383;
constexpr uint32_t kEventRuffianProduceLine = 128;

// What meFindClose is given to match: whether the class is of type 1, the match callback and what it matches against.
struct SearchMatch {
  uint32_t typeOne;
  scenePinataSearchMatchFunc match;
  const void* value;
};

// The match the inlined search setup picks: the class match when a class is asked, else the tag match when a tag is
// asked (its class classified), else none.
SearchMatch PickSearchMatch(const int32_t* classValue, const int32_t* tagValue) {
  const int32_t tagClass = *classValue;
  if (tagClass != kScenePinataClassAny) {
    return {scenePinataClassType(tagClass) == 1 ? 1u : 0u, meMatchPinataClass, classValue};
  }
  const int32_t tag = *tagValue;
  if (tag == kScenePinataTagAny) {
    return {0u, nullptr, nullptr};
  }
  return {scenePinataClassType(support::supportPinataTagClassify(tag)) == 1 ? 1u : 0u, meMatchPinataTag, tagValue};
}

// Whether the animal is a wildcard (its animal body's isWildcard, +0xB78). Retail quirk: without a body the original
// reads guest address 2936; natively that is no wildcard.
bool IsWildcard(const avatar::avatarInst_s* avatar) {
  const entity::entityBodyPinataInst_s* const body = avatar::avatarInstGetBody(avatar);
  return body != nullptr && reinterpret_cast<const entity::entityBodyPinataAnimalInst_s*>(body)->isWildcard != 0;
}

}  // namespace

// scenePinataSearchItemTestCandidate(candidate, context): the obstruction test on the candidate's avatar, the context
// the obstruction; a tail call in the original. Name proposed.
int32_t scenePinataSearchItemTestCandidate(scenePartitionInst_s* candidate, void* context) {
  void* const object = candidate->object;
  return static_cast<int32_t>(support::supportPinataAvatarCanBreakThroughObstruction(static_cast<avatar::avatarInst_s*>(object), static_cast<avatar::avatarInst_s*>(context)));
}
DETIP_NATIVE(sub_82546668, scenePinataSearchItemTestCandidate);

// scenePinataSearch_meIsObstructionBreakableByActor(context, avatar): for an obstruction, how many attempts the actor
// in the context's first word needs to break it; 0 for anything else.
uint32_t scenePinataSearch_meIsObstructionBreakableByActor(void* context, avatar::avatarInst_s* avatar) {
  if (support::supportPinataAvatarIsObstruction(avatar) == 0) {
    return 0;
  }
  avatar::avatarInst_s* const actor = *static_cast<const Ptr<avatar::avatarInst_s>*>(context);
  return support::supportPinataFightGetBreakAtemptsForObject(nullptr, actor, avatar);
}
DETIP_NATIVE(sub_82546AB8, scenePinataSearch_meIsObstructionBreakableByActor);

// meCanRuffianTargetCallback(context, avatar): whether a ruffian may go for the avatar: not an animal whose body holds
// it back, available for interaction, and not of tag class 7.
int32_t meCanRuffianTargetCallback([[maybe_unused]] void* context, avatar::avatarInst_s* avatar) {
  const int32_t tag = avatar::avatarInstGetTag(avatar);
  if (avatar::avatarInstGetClass(avatar) == 0 && IsWildcard(avatar)) {
    return 0;
  }
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(avatar) == 0) {
    return 0;
  }
  if (modding::variants::VariantImmune(avatar, modding::variants::Immunity::kRuffians)) {  // native only: a mod's variant
    return 0;
  }
  return support::supportPinataTagClassify(tag) == kClassFood ? 0 : 1;
}
DETIP_NATIVE(sub_82546BC0, meCanRuffianTargetCallback);

// meCanRuffianAttackCallback(ruffian, avatar): whether the ruffian can attack the avatar: for class 7 whether it has a
// food source, for classes 17 and 36 the answer to message 352, else how many attempts breaking it takes (0 for none).
int32_t meCanRuffianAttackCallback(void* context, avatar::avatarInst_s* avatar) {
  const int32_t cls = support::supportPinataTagClassify(avatar::avatarInstGetTag(avatar));
  if (cls == kClassFood) {
    return support::supportPinataMsg_Send_GetFoodSource(avatar) != nullptr ? 1 : 0;
  }
  if (cls == kClassAskFirst || cls == kClassAskSecond) {
    AnswerMsg msg{};
    obj::objMsgInit(&msg.head, kMsgCanBeAttacked);
    msg.answer = 0;
    obj::objInstSendMsg(reinterpret_cast<obj::objInst_s*>(avatar), &msg.head);
    return static_cast<int32_t>(msg.answer);
  }
  if (modding::variants::VariantImmune(avatar, modding::variants::Immunity::kRuffians)) {  // native only: a mod's variant
    return 0;
  }
  return static_cast<int32_t>(support::supportPinataFightGetBreakAtemptsForObject(nullptr, static_cast<avatar::avatarInst_s*>(context), avatar));
}
DETIP_NATIVE(sub_82546B10, meCanRuffianAttackCallback);

// scenePinataSearchItemFindAnyRuffianTarget(scene, avatar, pos, unused, unused, target, produce, unused, radius): one
// avatar within the radius the ruffian can attack (meCanRuffianAttackCallback), picked at random. One attached to a
// parent (a produce on its plant) makes the parent the target, the produce set to fall next and the story event sent;
// then *produce is the produce, else null. *target is null when nothing was found.
void scenePinataSearchItemFindAnyRuffianTarget(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused3, [[maybe_unused]] uint32_t unused4, avatar::avatarInst_s** target, avatar::avatarInst_s** produce, [[maybe_unused]] uint32_t unused7, float radius) {
  const scenePinataSearchFlags_s flags = kAnyTargetFlags;
  const int32_t searchClass = kScenePinataClassAny;
  const int32_t searchTag = kScenePinataTagAny;
  ds::dsList2_s list;
  ds::dsList2ConstructX(&list, kAvatarListBlockSize, 0, 0);
  const SearchMatch match = PickSearchMatch(&searchClass, &searchTag);
  // The original leaves the list's address in the unused register.
  meFindClose(scene, avatar, pos, match.typeOne, match.match, match.value, &flags, 0, radius, nullptr, 1, meCanRuffianAttackCallback, avatar, &list);
  const int32_t count = list.listSize;
  if (!(count > 0)) {
    *produce = nullptr;
    *target = nullptr;
    ds::dsList2Destruct(&list);
    return;
  }
  const uint32_t entrySize = list.blockSize;
  const float random = ml::RandomUnit();
  const float scaled = random * static_cast<float>(count);
  const int32_t index = static_cast<int32_t>(scaled);
  avatar::avatarInst_s* const found = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list.base.get() + static_cast<uint32_t>(index) * entrySize);
  avatar::avatarInst_s* const parent = support::supportPinataMsg_Send_GetParentAttachedTo(found, 1);
  if (parent == nullptr) {
    *produce = nullptr;
    *target = found;
    ds::dsList2Destruct(&list);
    return;
  }
  support::supportPinataMsg_Send_SetProduceWillFallNext(parent, support::supportPinataMsg_Send_GetFoodSource(found));
  game::gameEventSendCharacterFromTable(kEventRuffianProduce, kEventRuffianProduceLine, found, nullptr, nullptr, 1);
  *produce = found;
  *target = parent;
  ds::dsList2Destruct(&list);
}
DETIP_NATIVE(sub_82546670, scenePinataSearchItemFindAnyRuffianTarget);

// scenePinataSearchItemFindMostValuableRuffianTarget(scene, avatar, pos, unused, unused, distance): of every avatar of
// class 0 the ruffian can go for (meCanRuffianTargetCallback), searched without a radius under the default search
// flags with 0x100000 added, the one of the highest value above 0 (supportPinataMsg_Send_CalculateValue), or null.
avatar::avatarInst_s* scenePinataSearchItemFindMostValuableRuffianTarget(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused3, [[maybe_unused]] uint32_t unused4, float* distance) {
  const int32_t searchClass = kClassAnimals;
  const int32_t searchTag = kScenePinataTagAny;
  scenePinataSearchFlags_s flags;
  flags.attributes = kDefaultSearchFlags.attributes | kMostValuableExtraAttribute;
  flags.locations = kDefaultSearchFlags.locations;
  flags.ignore = kDefaultSearchFlags.ignore;
  float best = 0.0f;
  ds::dsList2_s list;
  ds::dsList2ConstructX(&list, kAvatarListBlockSize, 0, 0);
  const SearchMatch match = PickSearchMatch(&searchClass, &searchTag);
  meFindClose(scene, avatar, pos, match.typeOne, match.match, match.value, &flags, 0, best, distance, 1, meCanRuffianTargetCallback, nullptr, &list);
  avatar::avatarInst_s* result = nullptr;
  const auto* const end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list.top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list.base.get()); entry < end; ++entry) {
    avatar::avatarInst_s* const candidate = *entry;
    const float worth = static_cast<float>(support::supportPinataMsg_Send_CalculateValue(candidate, 0, 0));
    if (worth > best) {
      best = worth;
      result = candidate;
    }
  }
  // dsList2Destruct, inlined (the list is a local, so its fields are left as they were).
  ds::dsList2Destruct(&list);
  return result;
}
DETIP_NATIVE(sub_825468D8, scenePinataSearchItemFindMostValuableRuffianTarget);

}  // namespace detip::native::scene
