// scene_pinata_search, native: the pinata game's avatar searches: the small match and exclusion tests the searches are
// given, the close avatar search over the scene's partition (meFindClose and its per avatar test), and the closest and
// all in range searches by tag, class and state built on it.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <vector>

#include "game/debug/debug_algorithms.h"
#include "game/ds/ds_list2.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/profile.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kNoRadius = std::numeric_limits<float>::max();  // 0x82161304: FLT_MAX, the radius of an unbounded search
constexpr float kSmall = 0.5f;                                  // 0x820CC70C

// The partition's iteration slots: one per hit test workspace of the scene, taken while an iteration runs.
constexpr uint32_t kIteratorSlotCount = 3;

// What meFindClose hands the partition's iterator: the instances of the type one list (2) or of the others (1).
constexpr uint32_t kMaskTypeOne = 2;
constexpr uint32_t kMaskOthers = 1;

// The block size of the avatar lists the searches fill.
constexpr int32_t kAvatarListBlockSize = static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>));

// Whether a tag class is of type 1, as meFindClose's typeOne wants it.
uint32_t TypeOne(int32_t tagClass) {
  return scenePinataClassType(tagClass) == 1 ? 1u : 0u;
}

// meFindClose for one of the closest searches: the match given the tag or class it matches against, whether the class
// is of type 1, and stop at the closest; no list.
avatar::avatarInst_s* FindClosest(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t classOfMatch, scenePinataSearchMatchFunc match, const void* matchValue, float* distance, const scenePinataSearchFlags_s* flags, float radius, scenePinataSearchExtraFunc extra, void* extraValue) {
  return meFindClose(scene, avatar, pos, TypeOne(classOfMatch), match, matchValue, flags, 0, radius, distance, 1, extra, extraValue, nullptr);
}

// The squared distance on the ground plane from the search's position to the avatar, as meFindCloseAvatarIterator
// works it out.
float GroundDistanceSq(const scenePinataSearchClose_s* context, const avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  return DistanceSqXZ(context->pos, pos);
}

// An avatar the partition handed a closest search, with its place in the partition's walk.
struct CloseCandidate {
  avatar::avatarInst_s* avatar;
  float distanceSq;
  uint32_t visit;
};

// What a closest search tested nearest first gathers from the partition's walk: in range candidates of the right tag,
// and in the check mode every avatar the walk visits.
struct CloseGather {
  const scenePinataSearchClose_s* context;
  std::vector<CloseCandidate> candidates;
  std::vector<avatar::avatarInst_s*> visited;  // the check mode's
  bool keepVisited = false;
  uint32_t visits = 0;
};

int32_t CloseGatherCallback(scenePartitionInst_s* partitionInstance, void* data) {
  CloseGather* const gather = static_cast<CloseGather*>(data);
  const scenePinataSearchClose_s* const context = gather->context;
  avatar::avatarInst_s* const avatar = static_cast<avatar::avatarInst_s*>(partitionInstance->object.get());
  const uint32_t visit = gather->visits++;
  if (gather->keepVisited) {
    gather->visited.push_back(avatar);
  }
  if (avatar == context->self) {
    return 1;
  }
  if (context->match != nullptr && context->match(context->matchValue, avatar::avatarInstGetTag(avatar)) == 0) {
    return 1;
  }
  const float distanceSq = GroundDistanceSq(context, avatar);
  if (distanceSq < context->radiusSq) {
    gather->candidates.push_back({avatar, distanceSq, visit});
  }
  return 1;
}

// The tests of meFindCloseAvatarIterator after the tag's, which the nearest first order calls only until one passes.
bool PassesSearch(const scenePinataSearchClose_s* context, avatar::avatarInst_s* avatar) {
  player::playerInst_s* const player = player::playerMainGetHost();
  if (scenePinataSearchFlagsTestAvatarAgainst(avatar, context->flags, 0, player) == 0) {
    return false;
  }
  return context->extra == nullptr || context->extra(context->extraValue, avatar) != 0;
}

// Whether a search may test its matches nearest first: a closest search without a list, whose tests only read (so
// calling fewer of them, in another order, changes nothing): the tag matches, the search flags without the attribute
// tests (several ask the avatar by message), and no extra test but the two that only read.
bool NearestFirstApplies(const scenePinataSearchClose_s* context) {
  if (context->closest == 0 || context->list != nullptr || context->flags == nullptr || context->flags->attributes != 0) {
    return false;
  }
  const scenePinataSearchMatchFunc match = context->match;
  if (match != nullptr && match != meMatchPinataTag && match != meMatchPinataClass && match != meMatchPinataClassType) {
    return false;
  }
  const scenePinataSearchExtraFunc extra = context->extra;
  return extra == nullptr || extra == scenePinataSearchIsFree || extra == scenePinataSearchExcludeListCallback;
}

// Native only: the closest search's matches tested nearest first (docs/native_threading.md 10.2 and 16.2). The
// partition's walk is the original's, cube by cube with its stamps; each avatar it hands over is tested for its tag and
// range only, and the search flags and the extra test, the costly ones, then go through the candidates nearest first
// (ties in the walk's order) and stop at the first that passes. That is the avatar the original keeps: the first in
// the walk of the smallest distance among those passing every test. Not on the partition's cubes: an avatar's position
// is not always within the cubes it is filed in (a move reaches the partition later), so a cube's distance bounds
// nothing about the avatars found in it.
void FindClosestNearestFirst(scenePartitionCubeWorkspace_s* partition, const ml::mlIntVec_s* cubeMin, const ml::mlIntVec_s* cubeMax, uint32_t mask, uint32_t slot, scenePinataSearchClose_s* context) {
  thread_local CloseGather gather;
  gather.context = context;
  gather.candidates.clear();
  gather.visited.clear();
  gather.keepVisited = debug::debugAlgorithmsCheck();
  gather.visits = 0;
  scenePartition_meCommonIterator(partition, cubeMin, cubeMax, mask, CloseGatherCallback, slot, &gather);
  std::sort(gather.candidates.begin(), gather.candidates.end(), [](const CloseCandidate& a, const CloseCandidate& b) {
    if (a.distanceSq < b.distanceSq) {
      return true;
    }
    if (b.distanceSq < a.distanceSq) {
      return false;
    }
    return a.visit < b.visit;
  });
  for (const CloseCandidate& candidate : gather.candidates) {
    if (PassesSearch(context, candidate.avatar)) {
      context->bestSq = candidate.distanceSq;
      context->result = candidate.avatar;
      break;
    }
  }
  if (gather.keepVisited) {
    // The original's answer, from the same walk.
    scenePinataSearchClose_s original = *context;
    original.bestSq = original.radiusSq;
    original.result = nullptr;
    for (avatar::avatarInst_s* const avatar : gather.visited) {
      meFindCloseAvatarIterator(avatar, &original);
    }
    const bool same = original.result == context->result && (original.result == nullptr || original.bestSq == context->bestSq);
    debug::debugAlgorithmChecked(debug::AlgorithmCheck::kClosestAvatar, same, [&] { return std::format("nearest first found {} at {}, the walk {} at {} ({} candidates of {} visited)", static_cast<const void*>(context->result), context->bestSq, static_cast<const void*>(original.result), original.bestSq, gather.candidates.size(), gather.visits); });
  }
}

}  // namespace

// scenePinataSearchIsFree(context, avatar): whether nobody owns the pinata avatar (its juice's owner, +0x990, clear).
// Name proposed. Natively an avatar without juice counts as free.
int32_t scenePinataSearchIsFree([[maybe_unused]] void* context, avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* const juice = avatar::avatarInstGetJuice(avatar);
  return juice == nullptr || juice->owner == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82546C40, scenePinataSearchIsFree);

// scenePinataSearchExcludeListCallback(context, candidateAvatar): 0 when the candidate is in the context's list of
// avatars (a dsList2_s: from its base to its top), else 1.
int32_t scenePinataSearchExcludeListCallback(void* context, avatar::avatarInst_s* candidateAvatar) {
  const auto* const list = static_cast<const ds::dsList2_s*>(context);
  const auto* const end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list->top.get());
  for (const auto* entry = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(list->base.get()); entry < end; ++entry) {
    if (entry->get() == candidateAvatar) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_825470D8, scenePinataSearchExcludeListCallback);

// meMatchPinataTag(contextTagToMatch, candidateTag): whether the tag is the one asked for (any, for tag 1).
int32_t meMatchPinataTag(const void* context, int32_t candidateTag) {
  const int32_t tag = *static_cast<const int32_t*>(context);
  if (tag == kScenePinataTagAny) {
    return 1;
  }
  return tag == candidateTag ? 1 : 0;
}
DETIP_NATIVE(sub_82547290, meMatchPinataTag);

// meMatchPinataClass(contextClassToMatch, candidateTag): whether the tag's class is the one asked for (any, for 46).
int32_t meMatchPinataClass(const void* context, int32_t candidateTag) {
  const int32_t wanted = *static_cast<const int32_t*>(context);
  if (wanted == kScenePinataClassAny) {
    return 1;
  }
  return support::supportPinataTagClassify(candidateTag) == wanted ? 1 : 0;
}
DETIP_NATIVE(sub_825472B8, meMatchPinataClass);

// meMatchPinataClassType(contextClassTypeToMatch, candidateTag): whether the type of the tag's class is the one asked
// for (any, for 0); an unclassified tag has type 0.
int32_t meMatchPinataClassType(const void* context, int32_t candidateTag) {
  const uint32_t wanted = *static_cast<const uint32_t*>(context);
  if (wanted == 0) {
    return 1;
  }
  const uint32_t type = scenePinataClassType(support::supportPinataTagClassify(candidateTag));
  return type == wanted ? 1 : 0;
}
DETIP_NATIVE(sub_82547308, meMatchPinataClassType);

// meFindCloseAvatarIteratorCallback(partitionInstance, context): meFindCloseAvatarIterator on the instance's avatar.
int32_t meFindCloseAvatarIteratorCallback(scenePartitionInst_s* partitionInstance, void* context) {
  void* const object = partitionInstance->object;
  return meFindCloseAvatarIterator(static_cast<avatar::avatarInst_s*>(object), static_cast<scenePinataSearchClose_s*>(context));
}
DETIP_NATIVE(sub_82547438, meFindCloseAvatarIteratorCallback);

// meMatchPinataState(context, avatar): whether the avatar is in the state the context (a scenePinataSearchState_s)
// asks for: its residency (any for 0), its size (any for 0: 2 for a small one, whose juice's +0x2C is under 0.5, else
// 1) and its maturity (a mask of maturities; 1 matches any).
int32_t meMatchPinataState(void* context, avatar::avatarInst_s* avatar) {
  const auto* const state = static_cast<const scenePinataSearchState_s*>(context);
  const int32_t residency = state->residency;
  if (residency != 0 && support::supportPinataObjGetResidency(avatar) != residency) {
    return 0;
  }
  const int32_t size = state->size;
  if (size != 0) {
    const int32_t avatarSize = avatar::avatarInstGetJuice(avatar)->health < kSmall ? 2 : 1;
    if (avatarSize != size) {
      return 0;
    }
  }
  if (state->maturity == 1) {
    return 1;
  }
  const uint32_t maturity = support::supportPinataObjGetMaturity(avatar);
  return (maturity & state->maturity) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82547378, meMatchPinataState);

// scenePinataSearchFindClosestPinataTag(scene, avatar, pos, tag, unused, distance, flags, unused, radius): the closest
// avatar with that tag within the radius (meFindClose with meMatchPinataTag).
avatar::avatarInst_s* scenePinataSearchFindClosestPinataTag(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, [[maybe_unused]] uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, [[maybe_unused]] uint32_t unused2, float radius) {
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  return FindClosest(scene, avatar, pos, tagClass, meMatchPinataTag, &tag, distance, flags, radius, nullptr, nullptr);
}
DETIP_NATIVE(sub_82546C50, scenePinataSearchFindClosestPinataTag);

// scenePinataSearchFindClosestPinataTagCustom(scene, avatar, pos, tag, unused, distance, flags, extra, radius,
// extraValue): as scenePinataSearchFindClosestPinataTag, with an extra test of the caller's.
avatar::avatarInst_s* scenePinataSearchFindClosestPinataTagCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, [[maybe_unused]] uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, float radius, void* extraValue) {
  const int32_t tagClass = support::supportPinataTagClassify(tag);
  return FindClosest(scene, avatar, pos, tagClass, meMatchPinataTag, &tag, distance, flags, radius, extra, extraValue);
}
DETIP_NATIVE(sub_82546CE0, scenePinataSearchFindClosestPinataTagCustom);

// scenePinataSearchFindClosestInClassCustom(scene, avatar, pos, class, unused, distance, flags, extra, radius,
// extraValue): the closest avatar of that class (meFindClose with meMatchPinataClass), with an extra test of the
// caller's.
avatar::avatarInst_s* scenePinataSearchFindClosestInClassCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tagClass, [[maybe_unused]] uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, float radius, void* extraValue) {
  return FindClosest(scene, avatar, pos, tagClass, meMatchPinataClass, &tagClass, distance, flags, radius, extra, extraValue);
}
DETIP_NATIVE(sub_82546D78, scenePinataSearchFindClosestInClassCustom);

// meFindClose(scene, avatar, pos, typeOne, match, matchValue, flags, unused, radius, distance, closest, extra,
// extraValue, list): the avatars within the radius (unbounded for none above zero) of pos (the avatar's position for
// none) the scene's partition finds, through one of its three iteration slots (slot 0 when all are taken), each tested
// by meFindCloseAvatarIterator: the first, the closest or (with a list) all of them. Returns the result avatar, its
// distance stored at distance when given. Natively a closest search whose tests only read tests nearest first
// (FindClosestNearestFirst).
avatar::avatarInst_s* meFindClose(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t typeOne, scenePinataSearchMatchFunc match, const void* matchValue, const scenePinataSearchFlags_s* flags, [[maybe_unused]] uint32_t unused, float radius, float* distance, uint32_t closest, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list) {
  DETIP_ZONE("meFindClose");
  scenePinataSearchClose_s context{};
  context.self = avatar;
  if (pos == nullptr) {
    avatar::avatarPosGet(avatar, &context.pos);
  } else {
    context.pos = *pos;
  }
  context.match = match;
  context.matchValue = matchValue;
  context.flags = flags;
  context.extra = extra;
  context.extraValue = extraValue;
  context.closest = closest;
  context.list = list;
  context.radiusSq = radius > 0.0f ? radius * radius : kNoRadius;
  context.bestSq = context.radiusSq;
  context.result = nullptr;
  scenePartitionCubeWorkspace_s* const partition = &scene->partition;
  uint32_t slot = 0;
  for (uint32_t i = 0; i < kIteratorSlotCount; ++i) {
    if (partition->_common.isLocked[i] == 0) {
      partition->_common.isLocked[i] = 1;
      slot = i;
      break;
    }
  }
  ml::mlIntVec_s cubeMin;
  ml::mlIntVec_s cubeMax;
  scenePartition_meCalculateCubeMinMax(partition, &context.pos, &context.pos, radius > 0.0f ? radius : kNoRadius, &cubeMin, &cubeMax);
  const uint32_t mask = typeOne != 0 ? kMaskTypeOne : kMaskOthers;
  if (!debug::debugAlgorithmsOriginal() && NearestFirstApplies(&context)) {
    FindClosestNearestFirst(partition, &cubeMin, &cubeMax, mask, slot, &context);
  } else {
    scenePartition_meCommonIterator(partition, &cubeMin, &cubeMax, mask, meFindCloseAvatarIteratorCallback, slot, &context);
  }
  partition->_common.isLocked[slot] = 0;
  avatar::avatarInst_s* const result = context.result;
  if (result != nullptr && distance != nullptr) {
    *distance = std::sqrt(context.bestSq);
  }
  return result;
}
DETIP_NATIVE(sub_82547110, meFindClose);

// meFindCloseAvatarIterator(avatar, context): one avatar the partition found, tested against the search: not the
// searching avatar, its tag matching, passing the search flags for the host's player and the extra test, and within
// the radius on the ground plane. A match goes on the list, or becomes the result (the closest so far, or the first,
// which ends the iteration with 0). Returns 1 to go on.
int32_t meFindCloseAvatarIterator(avatar::avatarInst_s* avatar, scenePinataSearchClose_s* context) {
  if (avatar == context->self) {
    return 1;
  }
  if (context->match != nullptr && context->match(context->matchValue, avatar::avatarInstGetTag(avatar)) == 0) {
    return 1;
  }
  player::playerInst_s* const player = player::playerMainGetHost();
  if (scenePinataSearchFlagsTestAvatarAgainst(avatar, context->flags, 0, player) == 0) {
    return 1;
  }
  if (context->extra != nullptr && context->extra(context->extraValue, avatar) == 0) {
    return 1;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  const float distanceSq = DistanceSqXZ(context->pos, pos);
  if (!(distanceSq < context->radiusSq)) {
    return 1;
  }
  if (context->list != nullptr) {
    *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsList2Insert(context->list)) = avatar;
    return 1;
  }
  if (context->closest != 0) {
    if (distanceSq < context->bestSq) {
      context->bestSq = distanceSq;
      context->result = avatar;
    }
    return 1;
  }
  context->bestSq = distanceSq;
  context->result = avatar;
  return 0;
}
DETIP_NATIVE(sub_82547440, meFindCloseAvatarIterator);

// _scenePinataSearchFindAllInRangeCustom(scene, avatar, pos, tag, class, classType, unused, distance, radius, flags,
// extra, extraValue, list, keepList): every avatar in range onto the list (emptied first when keepList is set, else
// set up), matched by class type when classType is given (the type of class is the one matched; typeOne when classType
// is 1), else by class, else by tag (none for tag 1). Returns whether the list is not empty.
int32_t _scenePinataSearchFindAllInRangeCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, int32_t tagClass, uint32_t classType, [[maybe_unused]] uint32_t unused, float* distance, float radius, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, void* extraValue, ds::dsList2_s* list, uint32_t keepList) {
  const int32_t tagValue = tag;
  const int32_t classValue = tagClass;
  if (keepList != 0) {
    list->listSize = 0;
    list->top = list->base;
  } else {
    ds::dsList2ConstructX(list, kAvatarListBlockSize, 0, 0);
  }
  uint32_t typeOne = 0;
  scenePinataSearchMatchFunc match = nullptr;
  const void* matchValue = nullptr;
  uint32_t typeValue = 0;
  if (classType != 0) {
    typeValue = scenePinataClassType(tagClass);
    typeOne = classType == 1 ? 1u : 0u;
    match = meMatchPinataClassType;
    matchValue = &typeValue;
  } else if (tagClass != kScenePinataClassAny) {
    typeOne = TypeOne(tagClass);
    match = meMatchPinataClass;
    matchValue = &classValue;
  } else if (tag != kScenePinataTagAny) {
    typeOne = TypeOne(support::supportPinataTagClassify(tag));
    match = meMatchPinataTag;
    matchValue = &tagValue;
  }
  // The original leaves 1 in the unused register.
  meFindClose(scene, avatar, pos, typeOne, match, matchValue, flags, 1, radius, distance, 1, extra, extraValue, list);
  return list->base != list->top ? 1 : 0;
}
DETIP_NATIVE(sub_82546E00, _scenePinataSearchFindAllInRangeCustom);

// _scenePinataSearchFindAllInClassWithPinataStatusFlags(scene, avatar, pos, unused, class, unused, unused, flags,
// radius, size, residency, unused, list): every avatar in range of the class (any for 46) in the state asked for
// (meMatchPinataState: the size, the residency, any maturity) onto the list, set up first. Returns whether the list is
// not empty. Retail quirk: the tag it is given is overwritten with 1 before it is read, so a search of class 46 matches
// every tag.
int32_t _scenePinataSearchFindAllInClassWithPinataStatusFlags(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, [[maybe_unused]] uint32_t unused3, int32_t tagClass, [[maybe_unused]] uint32_t unused5, [[maybe_unused]] uint32_t unused6, const scenePinataSearchFlags_s* flags, float radius, int32_t size, int32_t residency, [[maybe_unused]] uint32_t unused10, ds::dsList2_s* list) {
  const int32_t classValue = tagClass;
  const int32_t tagValue = kScenePinataTagAny;
  scenePinataSearchState_s state{};
  state.maturity = 1;
  state.size = size;
  state.residency = residency;
  ds::dsList2ConstructX(list, kAvatarListBlockSize, 0, 0);
  uint32_t typeOne = 0;
  scenePinataSearchMatchFunc match = nullptr;
  const void* matchValue = nullptr;
  if (classValue != kScenePinataClassAny) {
    typeOne = TypeOne(classValue);
    match = meMatchPinataClass;
    matchValue = &classValue;
  } else {
    typeOne = TypeOne(support::supportPinataTagClassify(tagValue));
    match = meMatchPinataTag;
    matchValue = &tagValue;
  }
  // The original leaves the state's address in the unused register.
  meFindClose(scene, avatar, pos, typeOne, match, matchValue, flags, 0, radius, nullptr, 0, meMatchPinataState, &state, list);
  return list->base != list->top ? 1 : 0;
}
DETIP_NATIVE(sub_82546FA0, _scenePinataSearchFindAllInClassWithPinataStatusFlags);

}  // namespace detip::native::scene
