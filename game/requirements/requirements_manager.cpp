// requirements_manager, native: the requirement assets of every pinata tag (26 per tag, plus the just for fun
// variants), opened on demand and reference counted; and their memories on the network: packed into a create message,
// unpacked from one, and an event sent to the session's boxes.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "assets/assets.h"
#include "game/asset/asset.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_pending.h"
#include "game/requirements/requirements_support.h"
#include "game/modding/variants/variant_meals.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/live/live.h"
#include "game/net/net_pack.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements_net.h"
#include "game/requirements/requirements_net_pending.h"
#include "game/tags/tags.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::requirements {

namespace {

constexpr uint32_t kContainerSize = 0xF800;
constexpr char kBabyEatReq[] = "babyeatreq";   // 0x8213C5AC
constexpr char kJustForFun[] = "justforfun_";  // 0x8213CC18
constexpr char kEmpty[] = "";                  // 0x820A0E08
constexpr char kTwoStrings[] = "%s%s";         // 0x82111144
constexpr char kStar[] = "*";                  // 0x8211360C
constexpr uint32_t kAidTextSize = 128;

// The requirement asset of tag and req opened, or null when there is none (aid as GetReqAid leaves it).
const reqAnimal_Structure_s* OpenReq(int32_t tag, uint32_t req, uint32_t justForFun, bool& found) {
  uint8_t aid[8];
  found = requirementsManagerGetReqAid(aid, tag, req, justForFun) != 0;
  if (!found || !HoldsAid(aid)) {
    return nullptr;
  }
  return static_cast<const reqAnimal_Structure_s*>(asset::assetManOpen_821D1CD0(aid));
}

// A unit's requirement asset closed.
void CloseData(const reqAnimal_Structure_s* data) {
  asset::assetManCloseData(data);
}

// The aid of a requirement asset from the tag's stats: their requirement pattern with "[justforfun_]<req>" written over
// its '*'.
void ReqAidOfStats(const stats::statsManagerUnit_s* unit, uint32_t req, uint32_t justForFun, uint8_t* aid) {
  char pattern[kAidTextSize];
  libcmt::strncpy_s(pattern, kAidTextSize, unit->common.get()->assetFilters.requirementsFilter, kAidTextSize - 1);
  char* star = libcmt::strstr(pattern, kStar);
  uint32_t length = 0;
  while (pattern[length] != 0) {
    ++length;
  }
  const char* suffix = justForFun != 0 ? kJustForFun : kEmpty;
  libcmt::sprintf_s(star, kAidTextSize - length, kTwoStrings, suffix, support::supportPinataReqName(req));
  if (const char* const changed = modding::variants::VariantProgramFor(pattern); changed != nullptr) {
    libcmt::strncpy_s(pattern, kAidTextSize, changed, kAidTextSize - 1);  // native only: a mod's variants change it
  }
  asset::statsCommonGetStatsAidFromTag(pattern, aid);
}

// The just for fun requirements requirementsManagerOpen opens after the 26.
constexpr uint32_t kJustForFunRequirements[] = {5, 1, 10};

}  // namespace

// The requirements module's workspace (0x83D1B8B0).
requirementsWorkspace_s* requirementsGetWorkspace() {
  static requirementsWorkspace_s* const workspace = New<requirementsWorkspace_s>();
  return workspace;
}

// requirementsManagerInit(): the unit container (0xF800 bytes) and the lookup, and the default requirements opened
// ("babyeatreq").
void requirementsManagerInit() {
  requirementsWorkspace_s* workspace = requirementsGetWorkspace();
  ds::dsMemoryContainer_s& container = workspace->manager.list;
  gl::glMemClear1(&container, 0, sizeof(ds::dsMemoryContainer_s));
  container.firstUnit.node.prevPtr = nullptr;
  container.firstUnit.node.nextPtr = nullptr;
  container.firstUnit.sizeAllocated = kContainerSize;
  uint8_t* data = static_cast<uint8_t*>(gl::glMemAlloc(kContainerSize));
  container.firstUnit.base = data;
  container.firstUnit.top = data;
  container.alwaysClear = 0;
  container.allocSize = kContainerSize;
  container.lastUnit = &container.firstUnit;
  workspace->manager.lookup = static_cast<Ptr<requirementsManagerUnit_s>*>(gl::glMemAllocCleared(static_cast<uint32_t>(tags::End()) * sizeof(Ptr<requirementsManagerUnit_s>)));
  uint8_t aid[8];
  game::gameAssetRefGetAid(kBabyEatReq, aid);
  workspace->unknown_78 = 0;
  workspace->unknown_74 = 1;
  workspace->defaultRequirement = static_cast<const reqAnimal_Structure_s*>(asset::assetManOpen_821D1CD0(aid));
  workspace->manager.initialised = 1;
}
DETIP_NATIVE(sub_825356E0, requirementsManagerInit);

// requirementsManagerOpen(tag): the unit of tag with one more reference; on first use its 26 requirement assets and the
// just for fun ones are opened (null when the tag has none at all).
requirementsManagerUnit_s* requirementsManagerOpen(int32_t tag) {
  requirementsWorkspace_s* workspace = requirementsGetWorkspace();
  if (workspace->manager.initialised == 0) {
    requirementsManagerInit();
  }
  Ptr<requirementsManagerUnit_s>& slot = workspace->manager.lookup[tag];
  requirementsManagerUnit_s* unit = slot;
  if (unit == nullptr) {
    requirementsManagerOpenAhead(tag);
    for (uint32_t req = 0; req < kRequirementIndices; ++req) {
      bool found = false;
      const reqAnimal_Structure_s* data = OpenReq(tag, req, 0, found);
      if (data != nullptr && unit == nullptr) {
        unit = static_cast<requirementsManagerUnit_s*>(ds::dsMemoryContainerAlloc(&workspace->manager.list, sizeof(requirementsManagerUnit_s), 1, 4));
        unit->tag = tag;
        unit->refCount = 0;
        slot = unit;
      }
      if (unit != nullptr) {
        unit->requirements[req] = data;
      }
    }
    if (unit == nullptr) {
      return nullptr;
    }
    bool found = false;
    const reqAnimal_Structure_s* data = OpenReq(tag, 5, 1, found);
    if (found) {
      unit->justForFun5 = data;
    }
    data = OpenReq(tag, 1, 1, found);
    if (found) {
      unit->justForFun1 = data;
    }
    if (unit->justForFun5 != nullptr && unit->justForFun1 == nullptr) {
      unit->justForFun1 = unit->justForFun5;
    }
    data = OpenReq(tag, 10, 1, found);
    if (found) {
      unit->justForFun10 = data;
    }
    cheats::cheatsRequirementUnitsChanged();  // native only: the requirement cheats' slots (game/cheats)
  }
  ++unit->refCount;
  return unit;
}
DETIP_NATIVE(sub_825357B8, requirementsManagerOpen);

// requirementsManagerLookUp(unit, index): the requirement asset of index; in the just for fun mode its own variant
// where there is one. Index 25 is only answered for the first tag of a class.
const reqAnimal_Structure_s* requirementsManagerLookUp(const requirementsManagerUnit_s* unit, uint32_t index) {
  if (unit == nullptr) {
    return nullptr;
  }
  if (static_cast<int32_t>(index) == 25) {
    const int32_t tag = unit->tag;
    if (support::supportPinataAnimalGetBaseTag(tag) != tag) {
      return nullptr;
    }
  }
  if (player::playerInstGetJustForFunFlag() != 0 && index <= 10) {
    switch (index) {
      case 0:
      case 1:
        if (unit->justForFun5 != nullptr) {
          return unit->justForFun1;
        }
        break;
      case 5:
        if (unit->justForFun5 != nullptr) {
          return unit->justForFun5;
        }
        break;
      case 10:
        if (unit->justForFun10 != nullptr) {
          return unit->justForFun10;
        }
        break;
      default:
        break;
    }
  }
  return unit->requirements[index];
}
DETIP_NATIVE(sub_82535970, requirementsManagerLookUp);

// requirementsManagerRelease(): every unit's assets closed (a just for fun variant shared by 1 and 5 once) and its tag
// cleared, walking the container's units.
void requirementsManagerRelease() {
  ds::dsMemoryContainer_s& container = requirementsGetWorkspace()->manager.list;
  ds::dsMemoryContainerUnit_s* block = &container.firstUnit;
  uint8_t* at = container.firstUnit.base;
  if (at == container.firstUnit.top) {
    at = nullptr;
  }
  while (at != nullptr) {
    auto* unit = reinterpret_cast<requirementsManagerUnit_s*>(at);
    if (unit->tag > 0) {
      for (Ptr<const reqAnimal_Structure_s>& data : unit->requirements) {
        if (data != nullptr) {
          CloseData(data);
          data = nullptr;
        }
      }
      if (unit->justForFun5 != nullptr) {
        if (unit->justForFun5 != unit->justForFun1) {
          CloseData(unit->justForFun1);
          unit->justForFun1 = nullptr;
        }
        CloseData(unit->justForFun5);
        unit->justForFun5 = nullptr;
      }
      if (unit->justForFun10 != nullptr) {
        CloseData(unit->justForFun10);
        unit->justForFun10 = nullptr;
      }
      unit->tag = 0;
    }
    // The next unit, 4 byte aligned.
    const uintptr_t end = reinterpret_cast<uintptr_t>(at) + sizeof(requirementsManagerUnit_s);
    at = reinterpret_cast<uint8_t*>(end - ((end - 1) & 3) + 3);
    if (at >= static_cast<uint8_t*>(block->top)) {
      block = reinterpret_cast<ds::dsMemoryContainerUnit_s*>(static_cast<ds::dsLinkedListNode_s*>(block->node.nextPtr));
      at = block != nullptr ? static_cast<uint8_t*>(block->base) : nullptr;
    }
  }
  cheats::cheatsRequirementUnitsChanged();  // native only: the requirement cheats' slots (game/cheats)
}
DETIP_NATIVE(sub_82535A78, requirementsManagerRelease);

// requirementsManagerGetReqAid(aid, tag, req, justForFun) (name proposed; IDA: statsManagerOpen): the aid of the
// requirement asset: the stats' requirement pattern with "[justforfun_]<req>" written over its '*'. Whether it exists.
int32_t requirementsManagerGetReqAid(uint8_t* aid, int32_t tag, uint32_t req, uint32_t justForFun) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit == nullptr) {
    std::memset(aid, 0, 8);
    return 0;
  }
  ReqAidOfStats(unit, req, justForFun, aid);
  int32_t exists = 0;
  if (HoldsAid(aid)) {
    exists = asset::assetDbExists(aid);
  }
  --unit->refCount;
  return exists;
}
DETIP_NATIVE(sub_82535B80, requirementsManagerGetReqAid);

// requirementsManagerOpenAhead(tag) (native only): the requirement assets requirementsManagerOpen would open for a tag
// whose unit is not open, offered to the asset workers to build ahead of the game thread (assets::OpenAhead). It reads
// the tag's stats only when they are loaded already and opens and counts nothing, so the game's own calls stay as they
// were (docs/native_assets.md 4.2).
void requirementsManagerOpenAhead(int32_t tag) {
  requirementsWorkspace_s* workspace = requirementsGetWorkspace();
  if (workspace->manager.initialised == 0 || workspace->manager.lookup[tag] != nullptr) {
    return;
  }
  const stats::statsManagerUnit_s* stats = stats::statsManagerGetWorkspace()->lookup.get()[tag].get();
  if (stats == nullptr) {
    return;
  }
  uint8_t aid[8];
  for (uint32_t req = 0; req < kRequirementIndices; ++req) {
    ReqAidOfStats(stats, req, 0, aid);
    assets::OpenAhead(asset::LoadAid(aid));
  }
  for (const uint32_t req : kJustForFunRequirements) {
    ReqAidOfStats(stats, req, 1, aid);
    assets::OpenAhead(asset::LoadAid(aid));
  }
}

// requirementsManagerAddMemories(obj, memories, count) (name proposed): count unpacked memories added to the object's,
// each counted this visit as well.
void requirementsManagerAddMemories(avatar::avatarInst_s* obj, const requirementsMemory_s* memories, uint32_t count) {
  for (const requirementsMemory_s* memory = memories; count != 0; --count, ++memory) {
    const uint32_t times = static_cast<uint32_t>(memory->count);
    requirementsMemoryAdd(MemoryOf(obj), memory->eventId, memory->tag, memory->value, memory->level, memory->size, memory->state, memory->extra, times, times);
  }
}
DETIP_NATIVE(sub_82535E50, requirementsManagerAddMemories);

namespace {

// The pinata packs the memories use (0x83DBE370 + offset): the count, the event and the value; and the three whose
// bit counts size a packed memory.
constexpr uint32_t kPackMemoryCount = 0x1D0;
constexpr uint32_t kPackEvent = 0x2B0;
constexpr uint32_t kPackValue = 0x1B0;
constexpr uint32_t kPackMemoryA = 0x2C0;
constexpr uint32_t kPackMemoryB = 0x110;
constexpr uint32_t kPackMemoryC = 0x2B0;

constexpr uint32_t kGameIdBits = 21;     // what netPackCommonAvatarTo writes
constexpr uint32_t kEventEaten = 9;      // requirementsEvents_e: has eaten, sent as a whole memory
constexpr uint32_t kMsgRequirementsEvent = 150;
constexpr uint32_t kChannel = 6;
constexpr float kSmallJuice = 0.5f;      // 0x820CC70C: a juice smaller than this is of size class 2

uint32_t PackBits(uint32_t offset) {
  return net::netPackPinataGetPack(offset)->sizeInBits;
}

const ds::dsList_s* MemoriesOf(avatar::avatarInst_s* obj) {
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(obj->_teamData));
  return juice->memoryRequirements->memory;
}

}  // namespace

// requirementsSendToSessionMembers(msgId, buffer, bits): the message sent on channel 6 to every member of the session
// of key 0 that is connected (its user's flag 1) and has an address, while the session runs (states 2 to 4).
void requirementsSendToSessionMembers(uint32_t msgId, const uint8_t* buffer, uint32_t bits) {
  live::liveSessionInst_s* session = live::liveSessionGetWorkspace()->instances[0];
  if (session == nullptr) {
    return;
  }
  const int32_t state = session->mode;
  if (state != 2 && state != 4 && state != 3) {
    return;
  }
  live::liveSessionGroup_s* group = &session->group;
  const int32_t count = static_cast<int32_t>(group->uniqueRemoteCount);
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t key = static_cast<uint8_t>(group->uniqueRemoteKeys[i]);
    // The key's slot, the key sign extended as the original indexes it (natively none outside the four slots).
    const int32_t index = static_cast<int8_t>(key);
    const live::liveSessionGroupSlot_s* slot = index >= 0 && index < static_cast<int32_t>(live::kGroupSlots) ? &group->slots[index] : nullptr;
    const live::liveSessionUser_s* user = slot != nullptr ? static_cast<const live::liveSessionUser_s*>(slot->member) : nullptr;
    if (user == nullptr || (user->properties & 1u) == 0) {
      continue;
    }
    const live::liveNetworkAddress_s* address = live::liveSessionGroupGetAddress(group, key);
    if (address == nullptr) {
      continue;
    }
    live::liveMsgsOutboxSendEx(nullptr, live::kSessionKeyCurrent, 1, msgId, kChannel, nullptr, buffer, bits, address, 0, 1, 0, 0);
  }
}

// requirementsManagerPackMemories(buffer, obj, bits): the object's memories packed at *bits after a count (packed last,
// at the start), *bits moved past them.
void requirementsManagerPackMemories(uint8_t* buffer, avatar::avatarInst_s* obj, uint32_t* bits) {
  const ds::dsList_s* list = MemoriesOf(obj);
  const uint32_t start = *bits;
  *bits = start + PackBits(kPackMemoryCount);
  uint32_t count = 0;
  for (const uint8_t* entry = list->base; entry < list->top; entry += sizeof(requirementsMemory_s)) {
    const auto* memory = reinterpret_cast<const requirementsMemory_s*>(entry);
    const uint32_t written = net::netPackPinataCompressMemoryTo(buffer, static_cast<uint32_t>(memory->eventId), static_cast<uint32_t>(memory->tag), static_cast<uint32_t>(memory->value), static_cast<uint32_t>(memory->level), static_cast<uint32_t>(memory->size), static_cast<uint32_t>(memory->state), static_cast<uint32_t>(memory->count), static_cast<uint32_t>(memory->thisVisit), static_cast<uint32_t>(memory->extra), *bits);
    *bits += written;
    ++count;
  }
  net::netPackInstCompressTo(net::netPackPinataGetPack(kPackMemoryCount), buffer, &count, 0, start);
}
DETIP_NATIVE(sub_82535C88, requirementsManagerPackMemories);

// requirementsManagerUnpackMemories(buffer, bits, memories, count): the count unpacked at *bits, then that many
// memories into the array memories points at, *bits moved past them.
void requirementsManagerUnpackMemories(const uint8_t* buffer, uint32_t* bits, uint8_t* memories, uint32_t* count) {
  net::netPackInstCompressFrom(net::netPackPinataGetPack(kPackMemoryCount), buffer, count, 0, *bits);
  *bits += PackBits(kPackMemoryCount);
  if (*count == 0) {
    return;
  }
  for (uint32_t index = 0; index < *count; ++index) {
    const uint32_t read = net::netPackPinataCompressMemoryFrom(buffer, reinterpret_cast<net::netPackPinataMemory_s*>(memories), *bits);
    memories += sizeof(requirementsMemory_s);
    *bits += read;
  }
}
DETIP_NATIVE(sub_82535D58, requirementsManagerUnpackMemories);

// requirementsManagerGetPackedMemoriesSize(obj): the bits the object's memories pack into: per memory the three packs'
// bits, and the count.
uint32_t requirementsManagerGetPackedMemoriesSize(avatar::avatarInst_s* obj) {
  const ds::dsList_s* list = MemoriesOf(obj);
  const uint8_t* base = list->base;
  const uint8_t* top = list->top;
  uint32_t count = 0;
  if (base < top) {
    count = static_cast<uint32_t>(top - base - 1) / static_cast<uint32_t>(sizeof(requirementsMemory_s)) + 1;
  }
  return (PackBits(kPackMemoryA) + PackBits(kPackMemoryB) + PackBits(kPackMemoryC)) * count + PackBits(kPackMemoryCount);
}
DETIP_NATIVE(sub_82535DF0, requirementsManagerGetPackedMemoriesSize);

// requirementsManagerSendEvent(event, obj, actor, value): an event this box's object remembered, sent to every member
// of the session (message 150): the object's id, the event and the value, then the actor's id, or for an eaten event
// the whole memory of the actor (its tag, worth, level, logical size, size class and variant).
void requirementsManagerSendEvent(uint32_t event, avatar::avatarInst_s* obj, avatar::avatarInst_s* actor, uint32_t value) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
  net::netPackCommonAvatarTo(buffer, &obj->objectInstance._id.complete, 0, 1);
  uint32_t packed = event;
  net::netPackInstCompressTo(net::netPackPinataGetPack(kPackEvent), buffer, &packed, 0, kGameIdBits);
  packed = value;
  uint32_t bits = PackBits(kPackEvent) + kGameIdBits;
  net::netPackInstCompressTo(net::netPackPinataGetPack(kPackValue), buffer, &packed, 0, bits);
  bits += PackBits(kPackValue);
  uint32_t end = 0;
  if (event != kEventEaten) {
    net::netPackCommonAvatarTo(buffer, &actor->objectInstance._id.complete, bits, 1);
    end = bits + kGameIdBits;
  } else {
    const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(static_cast<void*>(actor->_teamData));
    const uint32_t sizeClass = juice->health < kSmallJuice ? 2u : 1u;
    // Retail quirk: without stats the level is read from address 668; natively it is 0.
    uint32_t level = 0;
    const stats::statsManagerUnit_s* unit = juice != nullptr ? static_cast<const stats::statsManagerUnit_s*>(juice->statsUnit) : nullptr;
    if (unit != nullptr && unit->common != nullptr) {
      level = static_cast<uint32_t>(unit->common.get()->gameLevel) & 0xFFFF;  // its low half, as the original reads it
    }
    int32_t worth = support::supportPinataMsg_Send_CalculateValue(actor, 0, 0);
    worth = std::max(worth, 0);
    const uint32_t tag = static_cast<uint32_t>(actor->_pinata.tag);
    const uint32_t variant = support::supportPinataAnimalGetVariantType(actor);
    const uint32_t logicalSize = support::supportPinataMsg_Send_GetLogicalSize(actor);
    end = net::netPackPinataCompressMemoryTo(buffer, kEventEaten, tag, static_cast<uint32_t>(worth), level, logicalSize, sizeClass, 1, 1, variant, bits) + bits;
  }
  requirementsSendToSessionMembers(kMsgRequirementsEvent, buffer, end);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82535EB8, requirementsManagerSendEvent);

}  // namespace detip::native::requirements
