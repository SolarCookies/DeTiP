// support_pinata_memory, native: a pinata's memories of what happened to it (being stung, fed, hit and the like). Each
// kind has an entry in the experience table: how long it is remembered, after how many memories it takes effect, how
// many can be kept, the body flag it sets and a callback.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_animal_support.h"
#include "game/support/support_pinata_animal_types.h"

namespace detip::native::support {

using namespace pinata_animal;

namespace {

// A memory's link type (actorMindMemory_s.id): 1 a pinata memory.
constexpr uint16_t kLinkTypeMemory = 1;

constexpr float kSecondsPerHour = std::bit_cast<float>(0x45610000u);  // 0x8216144C, 3600

// The body flags the watering can's experience sets by the stats' reaction to it (+0x43E for 1, +0x43D for 2).
constexpr uint32_t kFlagWateringCanLiked = 0x43E - 1040;
constexpr uint32_t kFlagWateringCanDisliked = 0x43D - 1040;

// The watering can experience's callback (the code at 0x82586FE0, which the function list does not split; unmarked):
// the body flag of the stats' reaction to the watering can set. Retail quirk: an actor without stats reads the reaction
// from address 0x564.
void meWateringCanExperience(avatar::avatarInst_s* pinata) {
  const uint32_t reaction = stats::statsActorAnimalGetWateringCanReaction(ActorStats(pinata)) & 0xFFu;
  actor::actorBodyInst_s* body = Body(pinata);
  if (reaction == 1) {
    BodyFlag(body, kFlagWateringCanLiked) = static_cast<uint8_t>(reaction);
    return;
  }
  if (reaction == 2) {
    BodyFlag(body, kFlagWateringCanDisliked) = 1;
  }
}

// The experience table (0x820D3828): an entry per memory kind from kind 1, 28 bytes each on the guest. Kinds past the
// eighth read the data after the table on the guest; natively there is none.
constexpr supportPinataMemoryExperience_s kExperiences[] = {
    {"Sick", 72.0f, 3, -1, -1, nullptr, 0},
    {"SpadeHit", 72.0f, 4, -1, 43, nullptr, 0},
    {"WateringCan", 24.0f, 1, -1, -1, meWateringCanExperience, 2},
    {"SicknessCause", 432.0f, 1, -1, -1, nullptr, 2},
    {"Played", 24.0f, 0, -1, -1, nullptr, 2},
    {"Investigated", 24.0f, 0, -1, -1, nullptr, 2},
    {"CheeredPlayer", 12.0f, 0, 1, -1, nullptr, 2},
    {"Stung", 24.0f, 0, 5, -1, nullptr, 0},
};

// The entry of a memory kind.
const supportPinataMemoryExperience_s& Experience(uint32_t kind) {
  return kExperiences[kind - 1];
}

// The memory links of `kind` from `link` on: the first one there, null when none is.
actor::actorMindPinataMemory_s* FindMemory(ds::dsLinkedListNode_s* link, int32_t kind) {
  for (; link != nullptr; link = link->nextPtr) {
    auto* memory = reinterpret_cast<actor::actorMindPinataMemory_s*>(link);
    if (memory->_memory.id == kLinkTypeMemory && memory->pinataMemoryId == kind) {
      return memory;
    }
  }
  return nullptr;
}

}  // namespace

// supportPinataMemoryAddExperience(pinata, kind, unused, b): a memory of the kind added with the table's length, take
// effect count and limit, never replacing the oldest.
void supportPinataMemoryAddExperience(avatar::avatarInst_s* pinata, uint32_t kind, [[maybe_unused]] uint32_t unused, uint32_t b) {
  if (supportPinataMemory_meSupportPinataMemoryCanAddMemory(pinata) == 0) {
    return;
  }
  const supportPinataMemoryExperience_s& entry = Experience(kind);
  supportPinataMemoryAddExperienceEx(pinata, entry.hours, kind, nullptr, b, static_cast<uint32_t>(entry.needed), static_cast<uint32_t>(entry.kept), 0);
}
DETIP_NATIVE(sub_82586CF0, supportPinataMemoryAddExperience);

// supportPinataMemoryAddExperienceEx(pinata, hours, kind, a, b, needed, kept, replace): a memory of the kind added. At
// the limit of kept memories the oldest is dropped first when `replace` is set, else nothing is added. Once the pinata
// has `needed` memories of the kind the experience's callback runs and its body flag is set. Retail quirk: with no
// memory of the kind to drop, the original unlinks through address 0.
void supportPinataMemoryAddExperienceEx(avatar::avatarInst_s* pinata, float hours, uint32_t kind, avatar::avatarInst_s* a, uint32_t b, uint32_t needed, uint32_t kept, uint32_t replace) {
  if (supportPinataMemory_meSupportPinataMemoryCanAddMemory(pinata) == 0) {
    return;
  }
  actor::actorMindInst_s* memories = Mind(pinata);
  actor::actorBodyInst_s* residence = Body(pinata);
  const supportPinataMemoryExperience_s& entry = Experience(kind);
  const int32_t flag = entry.flag;
  const supportPinataMemoryExperienceFunc callback = entry.callback;
  const int32_t count = static_cast<int32_t>(supportPinataMemoryGetCount(memories, static_cast<int32_t>(kind)));
  if (static_cast<int32_t>(kept) != -1 && !(count < static_cast<int32_t>(kept))) {
    if (replace == 0) {
      return;
    }
    ds::dsLinkedListNode_s* oldest = &supportPinataMemoryGetFirstMemory(memories, static_cast<int32_t>(kind))->_memory.link;
    ds::dsLinkedListNode_s* prev = oldest->prevPtr;
    if (prev != nullptr) {
      prev->nextPtr = oldest->nextPtr;
    }
    ds::dsLinkedListNode_s* next = oldest->nextPtr;
    if (next != nullptr) {
      next->prevPtr = oldest->prevPtr;
    }
    oldest->prevPtr = nullptr;
    oldest->nextPtr = nullptr;
    gl::glMemFree(oldest);
  }
  supportPinataMemory_meAddPinataMemory(memories, hours, kind, a, b);
  if (count + 1 < static_cast<int32_t>(needed)) {
    return;
  }
  if (callback != nullptr) {
    callback(pinata);
  }
  if (flag != -1) {
    BodyFlag(residence, static_cast<uint32_t>(flag)) = 1;
  }
}
DETIP_NATIVE(sub_82586D68, supportPinataMemoryAddExperienceEx);

// supportPinataMemoryGetFirstMemory(memories, kind): the first memory of the kind, or null.
actor::actorMindPinataMemory_s* supportPinataMemoryGetFirstMemory(actor::actorMindInst_s* memories, int32_t kind) {
  return FindMemory(memories->memoryListSentinel.nextPtr, kind);
}
DETIP_NATIVE(sub_82586E98, supportPinataMemoryGetFirstMemory);

// supportPinataMemoryGetNextMemory(memory, kind): the next memory of the kind after this one, or null.
actor::actorMindPinataMemory_s* supportPinataMemoryGetNextMemory(actor::actorMindPinataMemory_s* memory, int32_t kind) {
  return FindMemory(memory->_memory.link.nextPtr, kind);
}
DETIP_NATIVE(sub_82586F08, supportPinataMemoryGetNextMemory);

// supportPinataMemoryGetCount(memories, kind): how many memories of the kind there are.
uint32_t supportPinataMemoryGetCount(actor::actorMindInst_s* memories, int32_t kind) {
  uint32_t count = 0;
  for (ds::dsLinkedListNode_s* link = memories->memoryListSentinel.nextPtr; link != nullptr; link = link->nextPtr) {
    const auto* memory = reinterpret_cast<const actor::actorMindPinataMemory_s*>(link);
    if (memory->_memory.id == kLinkTypeMemory && memory->pinataMemoryId == kind) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_82586F78, supportPinataMemoryGetCount);

// supportPinataMemory_meAddPinataMemory(memories, hours, kind, a, b): a new memory linked in after the link found by
// following the previous links from the list's sentinel to their end (as the original walks it), lasting the hours in
// clock seconds at the garden clock's time scale, with where the avatar is. Retail quirk: without memory for it, its
// fields are written from address 0.
actor::actorMindPinataMemory_s* supportPinataMemory_meAddPinataMemory(actor::actorMindInst_s* memories, float hours, uint32_t kind, avatar::avatarInst_s* a, uint32_t b) {
  avatar::avatarInst_s* avatar = memories->actor;
  const float seconds = hours * kSecondsPerHour;
  const float length = seconds / pinata::pinataClockStateGetTimeScale(garden::gardenMainGetClock(ActorJuice(avatar)->garden));
  auto* memory = static_cast<actor::actorMindPinataMemory_s*>(gl::glMemAlloc(sizeof(actor::actorMindPinataMemory_s)));
  if (memory != nullptr) {
    gl::glMemClear1(memory, 0, sizeof(actor::actorMindPinataMemory_s));
    memory->_memory.time = length;
    memory->_memory.lifeTime = length;
    memory->_memory.id = kLinkTypeMemory;
    memory->_memory.reactionTime = memories->reactionTime;
    ds::dsLinkedListNode_s* last = &memories->memoryListSentinel;
    if (last->prevPtr != nullptr) {
      do {
        last = last->prevPtr;
      } while (last->prevPtr != nullptr);
    }
    ds::dsLinkedListNode_s* after = last->nextPtr;
    last->nextPtr = &memory->_memory.link;
    memory->_memory.link.prevPtr = last;
    memory->_memory.link.nextPtr = after;
    if (after != nullptr) {
      after->prevPtr = &memory->_memory.link;
    }
  }
  memory->pinataMemoryId = static_cast<int32_t>(kind);
  memory->type = static_cast<uint8_t>(Experience(kind).group);
  memory->extra = static_cast<int32_t>(b);
  memory->avatar = a;
  avatar::avatarPosGet(avatar, &memory->position);
  return memory;
}
DETIP_NATIVE(sub_82587028, supportPinataMemory_meAddPinataMemory);

// supportPinataMemory_meSupportPinataMemoryCanAddMemory(pinata): never on a client box, else whether the pinata is in
// a scene.
uint32_t supportPinataMemory_meSupportPinataMemoryCanAddMemory(avatar::avatarInst_s* pinata) {
  if (IsClient()) {
    return 0;
  }
  return pinata->scene != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_82587138, supportPinataMemory_meSupportPinataMemoryCanAddMemory);

}  // namespace detip::native::support
