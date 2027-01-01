// support_pinata_actor_state_anim, native: how the pinata states pick their animations: a random (or, in a live session
// that asks for it, a predictable) anim number and play time, and the serialisers of the state anim data.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_serialise.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"
#include "game/table/table.h"
#include "game/table/table_types.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

// The label of an anim of a prefix ("%s%d%s": the prefix, the number and an empty suffix), and the number of the extra
// anim a prefix may have past its counted ones.
constexpr const char* kLabelFormat = "%s%d%s";  // 0x82113F9C
constexpr const char* kEmptySuffix = "";        // 0x820A0E08
constexpr uint32_t kLabelSize = 32;
constexpr int32_t kExtraAnim = 6;
constexpr int32_t kLastAnimsAllocSize = 3;

// What tableAnimWeightsGetLoopMinMax reads of an anim's 16 byte weight as the support code uses it: the weight (+0)
// and its kind (+12): 0 a plain weight, 2 an anim that must follow the last one. The loop counts are at +4 and +8.
constexpr uint32_t kWeightPlain = 0;
constexpr uint32_t kWeightForced = 2;
constexpr uint32_t kWeightLoopsMin = 4;
constexpr uint32_t kWeightLoopsMax = 8;

// Whether the anims are picked at random: no live session, or one without the predictable anims flag (so both boxes of
// a session pick the same ones).
bool AnimsAtRandom() {
  return live::liveSessionGetPredictableAnims() == 0;
}

// A random number from 1 to count (the original's float truncation of unit * count + 1).
int32_t RandomFromOne(int32_t count) {
  const float range = static_cast<float>(count);
  return static_cast<int32_t>(RandomUnit() * range + 1.0f);
}

// The loop counts of an anim of a tag's row of the anim weights (its 16 byte weight's +4 and +8).
void AnimLoops(const table::tableAnimWeights_s* weights, int32_t tagIndex, int32_t animIndex, int32_t* loopsMin, int32_t* loopsMax) {
  const ds::dsList_s* list = weights->list;
  const auto* row = reinterpret_cast<const table::tableEntry_s*>(static_cast<uint8_t*>(list->base) + static_cast<uint32_t>(list->blockSize) * static_cast<uint32_t>(tagIndex));
  const uint8_t* weight = static_cast<uint8_t*>(row->data) + (static_cast<uint32_t>(animIndex) << 4);
  std::memcpy(loopsMin, weight + kWeightLoopsMin, sizeof(int32_t));
  std::memcpy(loopsMax, weight + kWeightLoopsMax, sizeof(int32_t));
}

}  // namespace

// supportPinataActorStateAnimRandomGetNew(count, cursor, zeroBased): a new anim number out of count: at random, in
// [0, count) when zeroBased is 1, else in [1, count] (both through the float truncation of the original); in a
// predictable live session the cursor's next number, wrapping. 0 for no anims.
int32_t supportPinataActorStateAnimRandomGetNew(int32_t count, int32_t* cursor, int32_t zeroBased) {
  if (count == 0) {
    return 0;
  }
  if (AnimsAtRandom()) {
    const float unit = RandomUnit();
    const float range = static_cast<float>(count);
    if (zeroBased == 1) {
      return static_cast<int32_t>(unit * range);
    }
    return static_cast<int32_t>(unit * range + 1.0f);
  }
  const int32_t current = *cursor;
  const int32_t next = current + 1;
  *cursor = next;
  if (zeroBased == 1) {
    if (!(next < count)) {
      *cursor = 0;
    }
  } else if (!(next < count + 1)) {
    *cursor = 1;
  }
  return current;
}
DETIP_NATIVE(sub_82552B68, supportPinataActorStateAnimRandomGetNew);

// supportPinataActorStateAnimRandomGetTime(min, max): a random play time between min and max; in a predictable live
// session their middle.
float supportPinataActorStateAnimRandomGetTime(float min, float max) {
  if (AnimsAtRandom()) {
    return RandomRange(min, max);
  }
  return (min + max) * 0.5f;
}
DETIP_NATIVE(sub_82552D00, supportPinataActorStateAnimRandomGetTime);

// supportPinataActorStateAnimListEntry_Serialise(stream, entry): an entry of the last anims list: its 32 byte anim
// prefix and the anim number played. Returns 1.
int32_t supportPinataActorStateAnimListEntry_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateAnimListEntry_s* entry) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateAnimListEntry_s)));
  serialise::RWString(stream, entry->animPrefix, kAnimPrefixSize, "animPrefix");
  serialise::RWInt(stream, &entry->animNumber, "animNumber");
  return 1;
}
DETIP_NATIVE(sub_82552DC8, supportPinataActorStateAnimListEntry_Serialise);

// supportPinataActorStateAnim_Serialise(stream, anim): the state anim data: the anim number and loops, their live
// session counterparts and the list of the last anims played. Returns 1.
int32_t supportPinataActorStateAnim_Serialise(serialise::serialiseStream_s* stream, supportPinataActorStateAnim_s* anim) {
  supportPinataActorStateAnimLayout_s* layout = AsStateAnimLayout(anim);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(supportPinataActorStateAnimLayout_s)));
  serialise::RWInt(stream, &layout->animationNumber, "animationNumber");
  serialise::RWInt(stream, &layout->numLoops, "numLoops");
  serialise::RWInt(stream, &layout->liveAnimationNumber, "liveAnimationNumber");
  serialise::RWInt(stream, &layout->liveNumLoops, "liveNumLoops");
  for (uint8_t* entry = ds::dsListSerialiseInitX(stream, &layout->lastAnimsList, static_cast<int32_t>(sizeof(supportPinataActorStateAnimListEntry_s)), "lastAnimsList", 0); entry != nullptr; entry = ds::dsListSerialiseLoopX(stream, layout->lastAnimsList, entry)) {
    supportPinataActorStateAnimListEntry_Serialise(stream, reinterpret_cast<supportPinataActorStateAnimListEntry_s*>(entry));
  }
  return 1;
}
DETIP_NATIVE(sub_82552E90, supportPinataActorStateAnim_Serialise);

// supportPinataActorStateAnimGetNextWeightedAnim(body, prefix, anim, number): the next anim of a prefix for the
// pinata's tag (its anims prefix1 to prefixN and possibly prefix6). With weights for the tag and more than one anim
// it is picked by weight: the anim played last for this prefix is left out (unless its weight is plain), and one
// marked to follow it is taken outright; it is stored in anim and number, remembered in the last anims list, and its
// loop count picked between the table's minimum and maximum. Returns 1 then. Otherwise number gets 1 for a single
// anim, or a random one (the extra anim in place of the last), and 0 is returned; a prefix ending in a digit, or with
// no anims, gives 0.
int32_t supportPinataActorStateAnimGetNextWeightedAnim(actor::actorBodyInst_s* body, const char* prefix, supportPinataActorStateAnim_s* anim, int32_t* number) {
  supportPinataActorStateAnimLayout_s* data = AsStateAnimLayout(anim);
  avatar::avatarInst_s* actor = body->actor;
  const anim::animTable_s* animTable = actor->_anim.table;

  // A prefix ending in a digit has no numbered anims. (The original reads the byte before an empty prefix; an empty one
  // is taken as not ending in a digit.)
  const size_t length = std::strlen(prefix);
  if (length != 0) {
    const char last = prefix[length - 1];
    if (last >= '0' && last <= '9') {
      *number = 0;
      return 0;
    }
  }
  const table::tableAnimWeights_s* weights = scene::scenePinataGetAnimWeights(app::appSceneGetPinata(actor->scene));
  int32_t count = avatar::avatarAnimTableGetAnimCount(actor, prefix);
  if (count == 0 || count == -1) {
    *number = 0;
    return 0;
  }
  const int32_t tagIndex = table::tableAnimWeightsGetTagIndex(weights, actor->_pinata.tag);

  // The prefix's entry in the last anims list, and the anim it played last.
  supportPinataActorStateAnimListEntry_s* entry = nullptr;
  if (data->lastAnimsList != nullptr) {
    const ds::dsList_s* list = data->lastAnimsList;
    auto* candidate = reinterpret_cast<supportPinataActorStateAnimListEntry_s*>(static_cast<uint8_t*>(list->base));
    const auto* listEnd = reinterpret_cast<const supportPinataActorStateAnimListEntry_s*>(static_cast<uint8_t*>(list->top));
    for (; candidate < listEnd; ++candidate) {
      if (gl::glStringCompareI(candidate->animPrefix, prefix) == 0) {
        entry = candidate;
        break;
      }
    }
  }
  const int32_t lastPlayed = entry != nullptr ? entry->animNumber : 0;

  char label[kLabelSize];
  const auto makeLabel = [&](int32_t animNumber) { avatar::avatarAnimTableGetLabel(prefix, animNumber, kEmptySuffix, label); };
  libcmt::sprintf_s(label, kLabelSize, kLabelFormat, prefix, kExtraAnim, kEmptySuffix);
  bool hasExtra = false;
  if (anim::animTableFindEntry(animTable, label) != nullptr) {
    hasExtra = true;
    ++count;
  }
  // The anim the i-th of count stands for: the extra anim takes the last place when there is one.
  const auto animAt = [&](int32_t i) { return hasExtra && i == count ? kExtraAnim : i; };

  int32_t forced = -1;
  int32_t total = 0;
  bool weighted = false;
  uint32_t weight = 0;
  uint32_t kind = 0;
  if (tagIndex != -1 && count >= 1) {
    for (int32_t i = 1; i <= count; ++i) {
      const int32_t candidate = animAt(i);
      makeLabel(candidate);
      table::tableAnimWeightsGetLoopMinMax(weights, tagIndex, label, &weight, &kind);
      if (kind == kWeightPlain || candidate != lastPlayed) {
        total += static_cast<int32_t>(weight);
      }
      if (kind == kWeightForced && candidate != lastPlayed) {
        forced = candidate;
      }
    }
    weighted = total != 0 && count > 1;
  }

  if (!weighted) {
    if (count == 1) {
      *number = 1;
      return 0;
    }
    const int32_t picked = RandomFromOne(count);
    *number = picked;
    if (hasExtra && picked == count) {
      *number = kExtraAnim;
    }
    return 0;
  }

  const float totalValue = static_cast<float>(total);
  const int32_t target = static_cast<int32_t>(RandomUnit() * totalValue);
  int32_t sum = 0;
  for (int32_t i = 1; i <= count; ++i) {
    const int32_t candidate = animAt(i);
    makeLabel(candidate);
    table::tableAnimWeightsGetLoopMinMax(weights, tagIndex, label, &weight, &kind);
    if (kind != kWeightPlain && candidate == lastPlayed && forced != candidate) {
      continue;
    }
    sum += static_cast<int32_t>(weight);
    const bool hit = forced != -1 ? candidate == forced : sum > target;
    if (!hit) {
      continue;
    }

    data->animationNumber = candidate;
    *number = candidate;
    if (entry == nullptr) {
      // Retail quirk: the tag index is looked up again and its answer dropped.
      table::tableAnimWeightsGetTagIndex(scene::scenePinataGetAnimWeights(app::appSceneGetPinata(actor->scene)), actor->_pinata.tag);
      if (data->lastAnimsList == nullptr) {
        data->lastAnimsList = ds::dsListAllocX(static_cast<int32_t>(sizeof(supportPinataActorStateAnimListEntry_s)), kLastAnimsAllocSize);
      }
      entry = static_cast<supportPinataActorStateAnimListEntry_s*>(ds::dsListInsert(&data->lastAnimsList));
      libcmt::strncpy_s(entry->animPrefix, kLabelSize, prefix, kLabelSize - 1);
    }
    entry->animNumber = candidate;

    // The loop count, between the anim's minimum and maximum in the weights table (1 and 1 without an entry).
    makeLabel(data->animationNumber);
    const int32_t animIndex = table::tableAnimWeightsGetAnimIndex(weights, tagIndex, label);
    int32_t loopsMin = 1;
    int32_t loopsMax = 1;
    if (animIndex != -1) {
      AnimLoops(weights, tagIndex, animIndex, &loopsMin, &loopsMax);
    }
    const float unit = RandomUnit();
    const float low = static_cast<float>(loopsMin);
    const float span = static_cast<float>(loopsMax - loopsMin + 1);
    data->numLoops = static_cast<int32_t>(low + span * unit);
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_82552608, supportPinataActorStateAnimGetNextWeightedAnim);

// The state anim's loops of the weighted anim picked (+4), and the anim number and loops another box picked (+8,
// +12), which the states read and write inline. Native only.
int32_t* supportPinataActorStateAnimGetNumLoops(supportPinataActorStateAnim_s* anim) {
  return &AsStateAnimLayout(anim)->numLoops;
}

int32_t* supportPinataActorStateAnimGetLiveAnimationNumber(supportPinataActorStateAnim_s* anim) {
  return &AsStateAnimLayout(anim)->liveAnimationNumber;
}

int32_t* supportPinataActorStateAnimGetLiveNumLoops(supportPinataActorStateAnim_s* anim) {
  return &AsStateAnimLayout(anim)->liveNumLoops;
}

}  // namespace detip::native::support
