// entity_strategy_pinata_animal_interest, native: what catches an animal's interest: the avatars around it are found
// (meFindClose with meIsCandidateOfInterest), each classified (food, a rival, a romance partner and so on), and the
// best one picked by the animal's own ranking of the classes, then by time of day, then by distance.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/garden/garden_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_strategy/entity_strategy_interrupt_support.h"
#include "game/entity/entity_strategy/entity_strategy_pending_interrupt.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_misc_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr float kRankScale = std::bit_cast<float>(0xBDE38E39u);  // 0x82161868: -1 / 9
constexpr float kRankOffset = 9.0f;                              // 0x82161580

constexpr uint32_t kInterestNone = 0;
constexpr uint32_t kInterestRankCount = 10;
// The interest classes run from 1 to 10 (0 is none), so the ranks by class need one more entry than there are ranks
// (the investigate order asset, aid_misc_pinata_actor_animal_strategy_investigateorder, holds 1 to 10).
constexpr uint32_t kInterestClassCount = kInterestRankCount + 1;

constexpr uint32_t kMsgCanInterest = 624;  // +4 the answer, +8 carried animals allowed
constexpr uint32_t kMsgIsCarried = 545;    // +4 the answer
constexpr uint32_t kMsgGetScare = 489;     // +20 f32 how scary
constexpr uint32_t kMsgIsSleeping = 430;   // +4 the answer
constexpr uint32_t kMemoryAvoid = 6;
constexpr uint32_t kBodyBusy = 1058;        // a flag byte: the animal is busy
constexpr uint32_t kBodyChecksTraps = 1094;  // a flag byte: the animal checks for traps

// The messages the interest asks (objMsg_s and its words).
struct MsgAnswer {
  obj::objMsg_s header;
  uint32_t answer;
};

struct MsgCanInterest {
  obj::objMsg_s header;
  uint32_t answer;
  uint32_t allowCarried;
};

struct MsgGetScare {
  obj::objMsg_s header;
  uint8_t unknown_04[16];
  float scare;  // +20
  uint8_t unknown_18[8];
};

// The candidate test as meFindClose calls it (its extra test, the parameters its extra value).
int32_t IsCandidate(void* data, avatar::avatarInst_s* target) {
  return static_cast<int32_t>(meIsCandidateOfInterest(static_cast<const entityStrategyPinataAnimalInterestParams_s*>(data), target));
}

}  // namespace

// entityStrategyPinataAnimalInterestClassify(strategy, target): what the target is to the animal: 1 for kinds 35 and
// 21, 3 a romance partner it meets the requirements of (else 6), 10 a cocoon that can be broken, 4 or 5 another
// animal (5 when cocooned) unless one could eat the other, 2 a sleeping pinata, 7 one it cannot eat, 8 food (kinds
// 25 and 36) it cannot eat, 9 kind 13, 6 kind 27 and 0 for nothing of interest.
uint32_t entityStrategyPinataAnimalInterestClassify(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = Actor(strategy);
  const int32_t kind = TagClass(target);
  if (kind == 35 || kind == 21) {
    return 1;
  }
  if (kind == 18) {
    const requirements::requirementsManagerUnit_s* romance = JuiceOf(actor)->requirementsUnit;
    if (romance == nullptr || romance->requirements[4] == nullptr) {
      return 6;
    }
    return requirements::requirementsMet(JuiceOf(actor)->garden, romance->requirements[4], target, 0, actor, nullptr) != 0 ? 3u : 6u;
  }
  if (kind == 0) {
    if (support::supportPinataAnimalCanEatAvatarEx(target, actor, 0) != 0 || support::supportPinataAnimalCanEatAvatarEx(actor, target, 0) != 0) {
      return kInterestNone;
    }
    if (support::supportPinataMsg_Send_HasCocoonAndCanBeDestroyed(target) != 0) {
      return 10;
    }
    // Stage 1 names the word cocooned; it is the target's isMature.
    return (target->_pinata.isMature == 0 ? 1u : 0u) + 4u;
  }
  if (kind == 27) {
    return 6;
  }
  if (kind == 5) {
    MsgAnswer msg = MakeMsg<MsgAnswer>(kMsgIsSleeping);
    msg.answer = 0;
    SendTo(target, &msg);
    if (msg.answer != 0) {
      return 2;
    }
    return support::supportPinataAnimalCanEatAvatarEx(actor, target, 0) != 0 ? kInterestNone : 7u;
  }
  if (kind == 25 || kind == 36) {
    if (support::supportPinataAnimalCanEatAvatarEx(actor, target, 0) == 0) {
      return 8;
    }
  }
  return kind == 13 ? 9u : kInterestNone;
}
DETIP_NATIVE(sub_824A65E8, entityStrategyPinataAnimalInterestClassify);

// entityStrategyPinataAnimalInterestSelectBestTarget(strategy, out, mustBeSeen, allowCarried, allowScary, allowBusy):
// the avatars of interest around the animal found within its interest range (the search kind by its body: 4 when
// +1139, 2 when +1140, else 1), and the best of them stored out. 1 when there was any.
uint32_t entityStrategyPinataAnimalInterestSelectBestTarget(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s** out, uint32_t mustBeSeen, uint32_t allowCarried, uint32_t allowScary, uint32_t allowBusy) {
  *out = nullptr;
  avatar::avatarInst_s* actor = Actor(strategy);
  app::appScene_s* scene = actor->scene;
  const float range = statsCommonGetInterestRange(Stats(actor));
  actor::actorBodyInst_s* body = ActorBody(actor);
  const uint32_t mode = BodyFlag(body, 1139) != 0 ? 3u : (BodyFlag(body, 1140) != 0 ? 1u : 0u) + 1u;
  // The search flags: attribute 2048 and the search kind as the locations. The original leaves the third word (ignore)
  // as its frame held it; natively it is 0.
  scene::scenePinataSearchFlags_s search{};
  search.attributes = 2048;
  // A jump table over the mode: 1 gives 1, 2 gives 2 and 3 gives 4 (0, which cannot happen, gives up).
  if (mode == 0) {
    return 0;
  }
  search.locations = mode == 1 ? 1u : mode == 2 ? 2u : 4u;
  entityStrategyPinataAnimalInterestParams_s params{};
  params.mustBeSeen = mustBeSeen;
  params.allowCarried = allowCarried;
  params.strategy = strategy;
  params.allowScary = allowScary;
  params.allowBusy = allowBusy;
  params.allowAvoided = 0;
  // The original also fills match data (any class, 46, and tag 1) it never passes: the search runs without a match.
  ds::dsList2_s found{};
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  scene::meFindClose(scene, actor, nullptr, 0, nullptr, nullptr, &search, 0, range, nullptr, 1, IsCandidate, &params, &found);
  const uint32_t count = found.listSize;
  ds::dsList2_s infos{};
  if (count != 0) {
    ds::dsList2ConstructX(&infos, static_cast<int32_t>(sizeof(entityStrategyPinataAnimalInterestInfo_s)), static_cast<int32_t>(count), 0);
    meBuildInterestInfoList(strategy, &infos, &found);
  }
  ds::dsList2Destruct(&found);
  if (count == 0) {
    return 0;
  }
  *out = meSelectInterest(strategy, &infos, range);
  ds::dsList2Destruct(&infos);
  return 1;
}
DETIP_NATIVE(sub_824A67B0, entityStrategyPinataAnimalInterestSelectBestTarget);

// meIsCandidateOfInterest(params, target): whether meFindClose should keep an avatar: the animal is willing (message
// 624), the avatar is of some interest, another animal is not carried (unless allowed), not scary and not busy (unless
// allowed), the animal has no avoid memory of it (unless allowed), it is not in a trap the animal checks for, and the
// animal can see it when asked.
uint32_t meIsCandidateOfInterest(const entityStrategyPinataAnimalInterestParams_s* params, avatar::avatarInst_s* target) {
  avatar::avatarInst_s* actor = Actor(params->strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  MsgCanInterest willing = MakeMsg<MsgCanInterest>(kMsgCanInterest);
  willing.answer = 1;
  willing.allowCarried = params->allowCarried;
  SendTo(actor, &willing);
  if (willing.answer == 0) {
    return 0;
  }
  const int32_t interest = static_cast<int32_t>(entityStrategyPinataAnimalInterestClassify(params->strategy, target));
  if (interest == 0) {
    return 0;
  }
  if (interest > 3 && interest <= 5) {
    if (params->allowCarried == 0) {
      MsgAnswer carried = MakeMsg<MsgAnswer>(kMsgIsCarried);
      carried.answer = 0;
      SendTo(target, &carried);
      if (carried.answer != 0) {
        return 0;
      }
    }
    if (params->allowScary == 0) {
      MsgGetScare scare = MakeMsg<MsgGetScare>(kMsgGetScare);
      SendTo(target, &scare);
      if (scare.scare > 0.0f) {
        return 0;
      }
    }
    if (params->allowBusy == 0 && BodyFlag(ActorBody(target), kBodyBusy) != 0) {
      return 0;
    }
  }
  if (params->allowAvoided == 0) {
    for (actor::actorMindPinataMemory_s* memory = support::supportPinataMemoryGetFirstMemory(ActorMind(actor), kMemoryAvoid); memory != nullptr; memory = support::supportPinataMemoryGetNextMemory(memory, kMemoryAvoid)) {
      if (memory->avatar == target) {
        return 0;
      }
    }
  }
  ml::mlVec pos;
  avatarPosGet(target, &pos);
  if (BodyFlag(body, kBodyChecksTraps) != 0) {
    if (support::supportPinataAnimalIsPositionInTrap(actor, &pos) == 0 || TagClass(target) == 13) {
      return 0;
    }
  }
  if (params->mustBeSeen != 0) {
    // The scene's visibility test from an avatar (the table at 0x82C4FD68, +12), which sceneMainPinataInit installs.
    const scene::sceneVisibilityCheckFromAvatarFunc seen = scene::sceneVisibilityGetStaticWorkspace()->checkFromAvatarFn;
    if (seen != nullptr && seen(actor, &pos, 1, nullptr, nullptr) == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824A6A20, meIsCandidateOfInterest);

// meSelectInterest(strategy, infos, range): the avatar of the list ranked best: highest class rank first, then the
// time score, then (with a time score) the latest time, else the nearest. The animal's ranking (_table.interestRanks)
// gives each of the ten classes (1 to 10) its place.
avatar::avatarInst_s* meSelectInterest(entityStrategyPinataAnimalInst_s* strategy, ds::dsList2_s* infos, float range) {
  const float rangeSquared = range * range;
  auto* first = reinterpret_cast<entityStrategyPinataAnimalInterestInfo_s*>(static_cast<uint8_t*>(infos->base));
  avatar::avatarInst_s* best = nullptr;
  ml::mlVec pos;
  avatarPosGet(Actor(strategy), &pos);
  constexpr float zero = 0.0f;
  uint32_t ranks[kInterestClassCount] = {};
  const uint32_t* order = strategy->_table.interestRanks;
  for (uint32_t i = 0; i < kInterestRankCount; ++i) {
    ranks[order[i]] = i;
  }
  auto* end = reinterpret_cast<entityStrategyPinataAnimalInterestInfo_s*>(static_cast<uint8_t*>(infos->top));
  if (!(first < end)) {
    return best;
  }
  float bestRank = zero;
  float bestTime = zero;
  float bestDistance = zero;
  float bestHour = zero;
  entityStrategyPinataAnimalInterestScores_s scores{};
  for (entityStrategyPinataAnimalInterestInfo_s* info = first; info < end; ++info) {
    const float hour = JuiceOf(info->avatar)->creationPlayedTime;
    meEvaluateInterest(&scores, &pos, info, ranks, rangeSquared);
    const float rank = scores.rank;
    const float distance = scores.nearness;
    const float time = scores.time;
    bool take = false;
    if (rank > bestRank) {
      take = true;
    } else if (rank == bestRank) {
      if (time > bestTime) {
        take = true;
      } else if (time == bestTime) {
        take = time > zero ? hour > bestHour : !(distance < bestDistance);
      }
    }
    if (take) {
      best = info->avatar;
      bestRank = rank;
      bestTime = time;
      bestDistance = distance;
      bestHour = hour;
    }
  }
  return best;
}
DETIP_NATIVE(sub_824A6C20, meSelectInterest);

// meEvaluateInterest(out, pos, info, ranks, rangeSquared): an avatar's three scores, each 0 to 1: its class's rank
// ((rank - offset) * scale), its time (1 when the animal's wake hour is not before the garden's time since the avatar's
// time, else 0) and its nearness (1 - distance squared over the range squared, 1 without a range).
void meEvaluateInterest(entityStrategyPinataAnimalInterestScores_s* out, const ml::mlVec* pos, const entityStrategyPinataAnimalInterestInfo_s* info, const uint32_t* ranks, float rangeSquared) {
  constexpr float one = 1.0f;
  constexpr float zero = 0.0f;
  const uint32_t rank = ranks[info->interest];
  const float rankScore = (static_cast<float>(rank) - kRankOffset) * kRankScale;
  avatar::avatarInst_s* avatar = info->avatar;
  out->rank = rankScore > one ? one : std::max(zero, rankScore);
  float time = zero;
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice != nullptr) {
    const stats::statsManagerUnit_s* unit = juice->statsUnit;
    const stats::statsCommon_s* stats = unit != nullptr ? static_cast<const stats::statsCommon_s*>(unit->common) : nullptr;
    if (unit != nullptr && stats != nullptr) {
      const garden::gardenMain_s* garden = entityScenePinataGarden(avatar->scene);
      const float since = (garden->playedSecs - juice->creationPlayedTime) / garden->time->timeScale;
      time = statsCommonGetWakeHour(stats) < since ? zero : one;
    }
  }
  out->time = time;
  ml::mlVec here;
  avatarPosGet(avatar, &here);
  const ml::mlVec delta = *pos - here;
  if (rangeSquared == zero) {
    out->nearness = one;
    return;
  }
  const float squared = LengthSq(delta);
  const float nearness = (squared - rangeSquared) / -rangeSquared;
  out->nearness = nearness > one ? one : std::max(zero, nearness);
}
DETIP_NATIVE(sub_824A6E38, meEvaluateInterest);

// meBuildInterestInfoList(strategy, infos, candidates): each candidate avatar appended to the info list with its
// class, the list grown by its growth step whenever it is full.
void meBuildInterestInfoList(entityStrategyPinataAnimalInst_s* strategy, ds::dsList2_s* infos, const ds::dsList2_s* candidates) {
  auto* end = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(static_cast<const uint8_t*>(candidates->top));
  for (auto* candidate = reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(static_cast<const uint8_t*>(candidates->base)); candidate < end; ++candidate) {
    uint8_t* top = infos->top;
    if (top == static_cast<uint8_t*>(infos->max)) {
      uint8_t* base = infos->base;
      const uint32_t used = static_cast<uint32_t>(top - base);
      const uint32_t size = static_cast<uint32_t>(infos->allocSize) * static_cast<uint32_t>(infos->blockSize) + used;
      auto* grown = static_cast<uint8_t*>(base != nullptr ? gl::glMemRealloc(base, size) : gl::glMemAlloc(size));
      infos->base = grown;
      infos->top = grown + used;
      infos->max = grown + size;
    }
    auto* entry = reinterpret_cast<entityStrategyPinataAnimalInterestInfo_s*>(static_cast<uint8_t*>(infos->top));
    infos->listSize = static_cast<uint16_t>(infos->listSize + 1);
    infos->top = static_cast<uint8_t*>(infos->top) + infos->blockSize;
    entry->avatar = *candidate;
    entry->interest = entityStrategyPinataAnimalInterestClassify(strategy, *candidate);
  }
}
DETIP_NATIVE(sub_824A6FA0, meBuildInterestInfoList);

}  // namespace detip::native::entity
