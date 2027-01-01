// garden_budget, native: the garden's budget (stage 1 game/garden/garden_budget.cpp): which species may be in the
// garden and which are unlocked, the scenes the budget makes exceptions for, the tags the garden holds and the memory
// and costs they take, the occupancy levels worked out from them, and whether an item fits.

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_trap_areas.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/budget/budget.h"
#include "game/garden/garden.h"
#include "game/garden/garden_items_pending.h"
#include "game/garden/garden_support.h"
#include "game/generator2/generator2_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The player ability set once any species is unlocked.
constexpr uint32_t kAbilityUnlocked = 189;

// The player message that asks whether a species is unlocked (the query, the tag, the answer): query 6, or 3 in the
// just for fun mode.
constexpr uint32_t kMsgPlayerSpeciesUnlocked = 653;
constexpr uint32_t kUnlockQuery = 6;
constexpr uint32_t kUnlockQueryJustForFun = 3;

struct playerQueryMsg_s {
  obj::objMsg_s header;
  uint32_t query;
  uint32_t tag;
  uint32_t answer;
};

// The requirement tests the unlock test reads: one that never unlocks (DoesNotJustComeIn), the one it reads as the
// level reached (CurrentGardenIsOfType, whose id the original compares with 1), and the species the entries after it are
// for (SelfIsOfTag).
constexpr uint32_t kReqNeverUnlocks = requirements::kEntryDoesNotJustComeIn;
constexpr uint32_t kReqPlayerLevel = requirements::kEntryCurrentGardenIsOfType;
constexpr uint32_t kReqSpeciesIs = requirements::kEntrySelfIsOfTag;

// The memory settings' word the memory limit comes from (0x82BEFE58 + 16 in the XEX), and the budget and costs assets.
constexpr uint32_t kMemorySettingsLimit = 0x200000;
constexpr const char* kBudgetAssetName = "tagbudgetdata";      // 82137854
constexpr const char* kCostsAssetName = "tagclassbudgetdata";  // 82137864

// The budget asset's totals the construct sums: the cost of tag 1108 is that of tags 1156, 1139 and 1116 together.
constexpr uint32_t kBudgetSumTag = 1108;
constexpr uint32_t kBudgetSumTagA = 1156;
constexpr uint32_t kBudgetSumTagB = 1139;
constexpr uint32_t kBudgetSumTagC = 1116;

// The costs table's two costs are kept scaled by 1024 once loaded.
constexpr uint32_t kCostShift = 10;

// The scene exceptions: a tag of 1 lets nothing through.
constexpr int32_t kNoTag = 1;

// The counted types (16 to 43; gardenBudget_meIsCountedType of the type less 16) and the one counted on its own.
constexpr uint32_t kFirstBudgetType = 16;
constexpr uint32_t kBudgetTypeSpan = 27;
constexpr int32_t kTypeLimited = 43;

// The bouncer board's save: the board, then the species' allowed flags.
constexpr const char* kNameBouncerBoard = "board";         // 82137844
constexpr const char* kNameBouncerBoardFlag = "banned";    // 8213784C
constexpr const char* kNameSpeciesCount = "speciesCount";  // native only: the flags by key (docs/native_tags.md 3.5)
constexpr const char* kNameSpeciesKey = "species";
constexpr uint32_t kSpeciesKeyChars = 128;

// The memory the budget counts: a fixed base and the four arenas of the gl memory workspace, and the virtual
// allocation sizes counted with it (slot 0) and with the audio memory (slot 1).
constexpr uint32_t kFixedMemory = 0x5200CC0;
constexpr uint32_t kMemoryArenas = 4;
constexpr uint32_t kVirtualSlotMemory = 0;
constexpr uint32_t kVirtualSlotAudio = 1;

// The species a new player starts with, and the full list the just for fun mode starts with (820E6578, 820E65B0).
constexpr int32_t kStarterTags[] = {1056, 1179, 1180, 859, 2168, 2169, 2162, 1044, 1050, 173, 734};
constexpr int32_t kAllStarterTags[] = {1056, 1179, 1180, 859, 2168, 2169, 2162, 1044, 1050, 860, 861, 862, 863, 864, 865, 866, 867, 799, 800, 801, 802, 734};

// The single tags the budget counts and limits.
constexpr int32_t kTag757 = 757;
constexpr int32_t kTag767 = 767;
constexpr int32_t kTag2221 = 2221;
constexpr int32_t kTag798 = 798;

// The occupancy's kinds: the tags' memory, the budget asset's cost, the costs table's costs.
constexpr uint32_t kKindMemory = 0;
constexpr uint32_t kKindCost = 1;
constexpr uint32_t kKindCosts = 2;

// The memory the garden may use is the limit less kMemoryReserved; memory counts as over above 64 MB of the 512 MB
// address range.
constexpr uint32_t kMemoryReserved = 0x20000 - 16072;
constexpr uint32_t kAddressRange = 0x20000000;
constexpr uint32_t kMemoryMark = 0x4000000;

constexpr float kCostsScale = 8.181656596661924e-08f;  // 821611D0, the costs to a level
constexpr float kPercent = 100.0f;                    // 8215C72C
constexpr float kHighestLevel = 0.995f;               // 82161330

// The bouncer board's allowed flags by key (native only, docs/native_tags.md 3.5): their count, then each species' key
// and flag in a serialising loop, the flags kept for a missing mod's species last. False, with nothing read, for a save
// without them (made before the keys), which keeps its flags by species index.
bool SerialiseSpeciesFlagsByKey(serialiseStream_s* stream, gardenSpeciesFlags_s& flags) {
  const bool reading = stream->streamType == serialise::kStreamRead;
  uint32_t count = static_cast<uint32_t>(flags.allowed.size() + flags.keptAllowed.size());
  if (serialise::RWInt(stream, &count, kNameSpeciesCount) == 0) {
    return false;
  }
  if (reading) {
    flags.keptAllowed.clear();
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t index = 0; index < count; ++index) {
    char key[kSpeciesKeyChars] = {};
    uint32_t allowed = 0;
    if (!reading) {
      const bool kept = index >= flags.allowed.size();
      const std::string& name = kept ? flags.keptAllowed[index - flags.allowed.size()].first : tags::Info(tags::SpeciesTag(index)).key;
      allowed = kept ? flags.keptAllowed[index - flags.allowed.size()].second : flags.allowed[index];
      std::snprintf(key, sizeof(key), "%s", name.c_str());
    }
    serialise::RWString(stream, key, kSpeciesKeyChars, kNameSpeciesKey);
    serialise::RWBool(stream, &allowed, kNameBouncerBoardFlag);
    if (!reading) {
      continue;
    }
    const int32_t tag = tags::IsForgotten(key) ? tags::kNoTag : tags::Find(key);
    const int32_t species = tags::SpeciesOf(tag);
    if (species >= 0) {
      flags.allowed[static_cast<size_t>(species)] = allowed;
    } else {
      flags.keptAllowed.emplace_back(key, allowed);
    }
  }
  stream->isSerialisingLoop = 0;
  return true;
}

// A species' slot in the bouncer board's flags and the generator's activation data (tags::SpeciesOf; the guest's tag - 3).
uint32_t SpeciesIndex(int32_t tag) {
  return static_cast<uint32_t>(tags::SpeciesOf(tag));
}

// The unit on the stack showing the scene the holder holds, or null.
const app::appSceneUnit_s* AppSceneOf(const app::appSceneUnit_s* holder) {
  if (holder == nullptr) {
    return nullptr;
  }
  const app::appScene_s* scene = holder->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  return AppSceneHolding(scene);
}

// Whether an app scene id is a trap area (the game's two and the mods') or Langston's shop, the scenes whose counting the
// budget treats apart (docs/native_budget.md 2.2).
bool IsSubGardenOrLangstonScene(int32_t id) {
  return app::IsTrapArea(id) || id == app::kAppSceneIdShopLangston;
}

// The budget exception of a scene id, null for an id past the table. A mod's trap area has that of the one it is like.
//
// Retail quirk: the original indexes the table with any id; one past it (49) reaches budgetOff. Natively such an id
// has no exception; the shipped scene ids stay below 49.
gardenBudgetException_s* Exception(gardenBudgetWorkspace_s* budget, uint32_t sceneId) {
  const uint32_t id = static_cast<uint32_t>(app::TrapAreaLike(static_cast<int32_t>(sceneId)));
  return id < kBudgetSceneIds ? &budget->exceptions[id] : nullptr;
}

// The entries of a tag's requirements the unlock test walks: those of the just for fun mode (when the tag has a set of
// its own for it) or its first requirement's.
const requirements::reqAnimal_Structure_s* UnlockEntries(const requirements::requirementsManagerUnit_s* unit) {
  if (player::playerGetWorkspace()->justForFunFlag != 0 && unit->justForFun5 != nullptr) {
    return unit->justForFun1;
  }
  return unit->requirements[0];
}

// The tag counters AddTag and RemoveTag both keep, moved by delta (1 or -1): all tags, the units toward the tag
// limit, the gates or tag 757 or the tags with lamps or tags 767, 2221 or 798 (the first that fits), and in a trap area
// or Langston's shop the counted types' counts.
void CountTag(gardenBudgetWorkspace_s* budget, int32_t tag, int32_t type, uint32_t delta, int32_t inSubGardenOrLangston) {
  budget->totalTagCount += delta;
  const uint32_t units = ::detip::native::support::supportPinataTag_meCountsTowardsTagLimit(tag);
  budget->tagLimitUnits = delta == 1u ? units + budget->tagLimitUnits : budget->tagLimitUnits - units;
  if (::detip::native::support::supportPinataTagIsGate(tag) != 0) {
    budget->gateCount += delta;
  } else if (tag == kTag757) {
    budget->tag757Count += delta;
  } else if (::detip::native::support::supportPinataTagGetNumberOfLamps(tag) != 0) {
    budget->lampTagCount += delta;
  } else if (tag == kTag767) {
    budget->tag767Count += delta;
  } else if (tag == kTag2221) {
    budget->tag2221Count += delta;
  } else if (tag == kTag798) {
    budget->tag798Count += delta;
  }
  const uint32_t counted = static_cast<uint32_t>(type) - kFirstBudgetType;
  if (inSubGardenOrLangston != 0 && counted <= kBudgetTypeSpan && gardenBudget_meIsCountedType(counted) != 0) {
    if (type == kTypeLimited) {
      budget->limitedCount += delta;
    } else {
      budget->countedCount += delta;
    }
  }
}

}  // namespace

// gardenBudgetGet(): the global garden budget, made (cleared) on first use.
gardenBudgetWorkspace_s* gardenBudgetGet() {
  static gardenBudgetWorkspace_s* const budget = New<gardenBudgetWorkspace_s>();
  return budget;
}

// gardenBudgetSetSpeciesAllowed(garden, tag, allowed) (name proposed): whether a species is allowed; once allowed, it
// is no longer activated in the generator (when it is a usable pinata species there).
void gardenBudgetSetSpeciesAllowed(gardenMain_s* garden, int32_t tag, uint32_t allowed) {
  if (garden->bouncerBoard.board == nullptr) {
    return;
  }
  gardenBouncerBoardFlags(&garden->bouncerBoard).allowed[SpeciesIndex(tag)] = allowed;
  if (allowed == 0) {
    return;
  }
  const generator2::generator2Generator_s* generator = garden->scene->game->generator;
  if (generator == nullptr) {
    return;
  }
  generator2::generator2ActiveList_s* activeList = generator->activeList;
  if (::detip::native::support::supportPinataTagClassify(tag) != 0) {
    return;
  }
  // Retail reads the entry from address 0 on when the active list is missing; natively there is no entry then.
  if (activeList == nullptr) {
    return;
  }
  generator2::generator2ActivationData_s& entry = activeList->activeData[SpeciesIndex(tag)];
  if (entry.isUsable == 0) {
    return;
  }
  entry.isActivated = 0;
}
DETIP_NATIVE(sub_824DBB30, gardenBudgetSetSpeciesAllowed);

// gardenBudgetUnlockSpecies(garden, species, flags) (name proposed): a species that may be unlocked is: marked,
// allowed as flags says, the budget avatar told, and the session told by the host.
void gardenBudgetUnlockSpecies(gardenMain_s* garden, int32_t species, uint32_t a) {
  gardenBouncerBoardWorkspace_s& board = garden->bouncerBoard;
  if (board.board == nullptr) {
    return;
  }
  gardenSpeciesFlags_s& flags = gardenBouncerBoardFlags(&board);
  if (flags.unlockable[SpeciesIndex(species)] == 0) {
    return;
  }
  flags.unlocked[SpeciesIndex(species)] = 1;
  gardenBudgetSetSpeciesAllowed(garden, species, a);
  ::detip::native::support::supportPinataMsg_Send_AbilityModify(board.board, kAbilityUnlocked, 1u);
  if (live::liveSessionInstIsHosting(0u) != 0) {
    gardenBudgetSendSpeciesUnlocked(species, a);
  }
}
DETIP_NATIVE(sub_824DBBC0, gardenBudgetUnlockSpecies);

// gardenBudgetSetException(tag, value) (name proposed; IDA has rex_gardenBudgetGetException, but it stores): the
// budget exception of the main scene's id (29 when it is not on the stack) set.
void gardenBudgetSetException(int32_t tag, int32_t value) {
  const app::appSceneUnit_s* unit = AppSceneOf(app::appSceneGetWorkspace()->activeScene);
  const int32_t id = unit != nullptr ? unit->id : app::kAppSceneIdNone;
  gardenBudgetException_s* exception = Exception(gardenBudgetGet(), static_cast<uint32_t>(id));
  if (exception == nullptr) {
    return;
  }
  exception->value = static_cast<uint32_t>(value);
  exception->tag = tag == kNoTag ? kNoTag : tag;
}
DETIP_NATIVE(sub_824DC068, gardenBudgetSetException);

// gardenBudgetIsSubGardenOrLangstonShowing() (name proposed): 1 when the main scene or the sub scene is a trap area or
// Langston's shop (never for the main garden).
int32_t gardenBudgetIsSubGardenOrLangstonShowing() {
  const app::appSceneWorkspace_s* workspace = app::appSceneGetWorkspace();
  const app::appSceneUnit_s* main = AppSceneOf(workspace->activeScene);
  if (main != nullptr && IsSubGardenOrLangstonScene(main->id)) {
    return 1;
  }
  const app::appSceneUnit_s* sub = AppSceneOf(workspace->reallyActiveScene);
  if (sub != nullptr && IsSubGardenOrLangstonScene(sub->id)) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_824DC0E8, gardenBudgetIsSubGardenOrLangstonShowing);

// gardenBudgetIsInSubGardenOrLangston() (IDA's meGetMainGarden): 1 when the main scene is a trap area or Langston's
// shop (never for the main garden).
int32_t gardenBudgetIsInSubGardenOrLangston() {
  const app::appSceneUnit_s* main = AppSceneOf(app::appSceneGetWorkspace()->activeScene);
  return main != nullptr && IsSubGardenOrLangstonScene(main->id) ? 1 : 0;
}
DETIP_NATIVE(sub_824DC1B0, gardenBudgetIsInSubGardenOrLangston);

// gardenBudget_meIsCountedType(type) (name proposed): the switch over types 0 to 27: 1 for 0, 1, 9, 12, 20 and 27,
// else 0. The original has no range check; only those types reach it, and natively any other reads 0.
int32_t gardenBudget_meIsCountedType(uint32_t type) {
  switch (type) {
    case 0:
    case 1:
    case 9:
    case 12:
    case 20:
    case 27:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_824DC220, gardenBudget_meIsCountedType);

// gardenBudgetIsStarterTag(tag) (name proposed): 1 when tag is one of the species a player starts with (the 11, or the
// 22 in the just for fun mode).
int32_t gardenBudgetIsStarterTag(int32_t tag) {
  if (player::playerGetWorkspace()->justForFunFlag == 0) {
    for (const int32_t starter : kStarterTags) {
      if (tag == starter) {
        return 1;
      }
    }
    return 0;
  }
  for (const int32_t starter : kAllStarterTags) {
    if (tag == starter) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_824DD238, gardenBudgetIsStarterTag);

// gardenBudgetTick() (name from IDA): the memory the garden uses, kept in the budget: the four memory arenas in use
// (each counted when it is set up) plus a fixed base and the first virtual allocation size (memoryInUse), and the
// audio memory plus the second (audioInUse). The memory figures come through pending accessors (garden_items_pending.h)
// until the native allocator gives them a meaning.
void gardenBudgetTick() {
  uint32_t used = kFixedMemory;
  for (uint32_t arena = 0; arena < kMemoryArenas; ++arena) {
    const uint32_t inUse = gl::glMemArenaIsSetUp(arena) != 0 ? gl::glMemArenaGetBytesInUse(arena) : 0u;
    used += inUse;
  }
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  budget->audioInUse = gl::glMemDebugGetVirtualAllocationSize(kVirtualSlotAudio) + audio::audioMainGetCounters()->physicalBytes;
  budget->memoryInUse = gl::glMemDebugGetVirtualAllocationSize(kVirtualSlotMemory) + used;
}
DETIP_NATIVE(sub_824DBFB8, gardenBudgetTick);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (name from IDA): whether one more of tag fits the garden, the counted
// classes' limits of the trap areas and Langston's shop first, then the space check (budget::CheckTag,
// game/budget/budget_rules.cpp has the rules). A refusal is recorded for the tag won't fit messages.
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass) {
  return budget::CheckTag(tag, tagClass, budget::CheckFrom::kTagAvailable);
}
DETIP_NATIVE(sub_824DC2B8, gardenBudgetGetIsTagAvailable);

// gardenBouncerBoardWorkspace_Serialise(stream, workspace): the board pointer, then the allowed flags in a serialising
// loop. The original saves the 166 flags (+1332) by species index; natively a save names each species by key, with
// its flag (and the flags kept for species of a missing mod), and a save from before is read by index. Returns 1.
int32_t gardenBouncerBoardWorkspace_Serialise(serialiseStream_s* stream, gardenBouncerBoardWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenBouncerBoardWorkspace_s)));
  serialise::RWPointer(stream, &workspace->board, kNameBouncerBoard);
  gardenSpeciesFlags_s& flags = gardenBouncerBoardFlags(workspace);
  if (SerialiseSpeciesFlagsByKey(stream, flags)) {
    return 1;
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t species = 0; species < tags::kBaseSpeciesCount && species < flags.allowed.size(); ++species) {
    serialise::RWBool(stream, &flags.allowed[species], kNameBouncerBoardFlag);
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_824DBDB0, gardenBouncerBoardWorkspace_Serialise);

// gardenBudgetSetAvatar(garden, avatar) (name proposed): the budget's avatar set, and for every species (tags 3 to
// 168) whether it may be unlocked and whether it already is: the active player is asked through the player message
// 653 (3 in the just for fun mode, else 6). The avatar is told when any species is unlocked.
void gardenBudgetSetAvatar(gardenMain_s* garden, avatar::avatarInst_s* avatar) {
  gardenBouncerBoardWorkspace_s& board = garden->bouncerBoard;
  board.board = avatar;
  gardenSpeciesFlags_s& flags = gardenBouncerBoardFlags(&board);
  uint32_t anyUnlocked = 0;
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    const int32_t tag = tags::SpeciesTag(species);
    const uint32_t unlockable = gardenBudgetCanUnlockSpecies(tag);
    flags.unlockable[species] = unlockable;
    uint32_t unlocked = 0;
    if (board.board != nullptr && unlockable != 0) {
      const uint32_t query = player::playerGetWorkspace()->justForFunFlag != 0 ? kUnlockQueryJustForFun : kUnlockQuery;
      player::playerInst_s* active = player::playerInstGetCurrentPlayer();
      if (active != nullptr) {
        playerQueryMsg_s msg;
        obj::objMsgInit(&msg.header, kMsgPlayerSpeciesUnlocked);
        msg.query = query;
        msg.tag = static_cast<uint32_t>(tag);
        msg.answer = 0;
        player::playerInstSendMessage(active, &msg);
        unlocked = msg.answer != 0 ? 1u : 0u;
      }
    }
    flags.unlocked[species] = unlocked;
    anyUnlocked |= unlocked;
  }
  if (anyUnlocked != 0) {
    ::detip::native::support::supportPinataMsg_Send_AbilityModify(board.board, kAbilityUnlocked, 1u);
  }
}
DETIP_NATIVE(sub_824DBA20, gardenBudgetSetAvatar);

// gardenBudgetConstruct() (name from IDA): the budget cleared, its memory limit from the memory settings, its two
// assets opened: the budget (whose cost of tag 1108 is made the sum of three others) and the costs table (45 entries
// whose two costs are scaled by 1024), every scene's exception set to let nothing through, and the memory and occupancy
// brought up to date.
void gardenBudgetConstruct() {
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  gl::glMemClear1(budget, 0, static_cast<uint32_t>(sizeof(gardenBudgetWorkspace_s)));
  budget::PerTagCleared();  // native only: the per tag words the guest cleared with the workspace (docs/native_tags.md 3.3)
  budget->memoryLimit = kMemorySettingsLimit;
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(kBudgetAssetName, aid);
  gardenBudgetData_s* data = static_cast<gardenBudgetData_s*>(asset::assetManOpen_821D1CD0(aid));
  budget->budgetData = data;
  std::vector<uint32_t>& tagCosts = data->costs;
  if (tagCosts.size() < static_cast<size_t>(tags::End())) {  // native only: a word for every tag id (docs/native_tags.md 3.3)
    tagCosts.resize(static_cast<size_t>(tags::End()), 0u);
    budget::AddModItemCosts(tagCosts);
  }
  tagCosts[kBudgetSumTag] = tagCosts[kBudgetSumTagA] + tagCosts[kBudgetSumTagB] + tagCosts[kBudgetSumTagC];
  game::gameAssetRefGetAid(kCostsAssetName, aid);
  budget->costs = static_cast<gardenBudgetCostTable_s*>(asset::assetManOpen_821D1CD0(aid));
  for (uint32_t entry = 0; entry < kBudgetClasses; ++entry) {
    gardenBudgetCost_s& cost = budget->costs->classes[entry];
    cost.cost = cost.cost << kCostShift;
    cost.memory = cost.memory << kCostShift;
  }
  budget->totalPhysical = 0;
  budget->totalVirtual = 0;
  budget->totalCosts = 0;
  for (gardenBudgetException_s& exception : budget->exceptions) {
    exception.tag = kNoTag;
  }
  budget->budgetOff = 0;
  budget->unknown_6DE8 = 0;
  gardenBudgetTick();
  budget->occupancyDirty = 1;
  meUpdateOccupancyLevels();
  budget::LedgerCleared();  // native only: the points ledger (game/budget)
}
DETIP_NATIVE(sub_824DBE80, gardenBudgetConstruct);

// gardenBudgetCanUnlockSpecies(tag) (name proposed): whether a species may be unlocked: a usable tag that is not a
// pest, with no requirements, or with requirements (the just for fun set in that mode) that hold no "never unlocks"
// entry and, when a "player level" entry is not behind a "species is" entry for another tag, a level of 1.
uint32_t gardenBudgetCanUnlockSpecies(int32_t tag) {
  if (::detip::native::support::supportPinataTagIsUsable(tag) == 0) {
    return 0;
  }
  if (::detip::native::support::supportPinataTagIsPest(tag) != 0) {
    return 0;
  }
  requirements::requirementsManagerUnit_s* unit = requirements::requirementsManagerOpen(tag);
  if (unit == nullptr) {
    return 1;
  }
  const requirements::reqAnimal_Structure_s* entries = UnlockEntries(unit);
  bool unlockable = true;
  for (const requirements::reqAnimal_Structure_s* entry = entries; entry != nullptr && entry->type != 0; ++entry) {
    if (entry->type == kReqNeverUnlocks) {
      unlockable = false;
      break;
    }
  }
  if (unlockable) {
    bool speciesMatches = true;
    for (const requirements::reqAnimal_Structure_s* entry = entries; entry != nullptr && entry->type != 0; ++entry) {
      if (entry->type == kReqPlayerLevel && speciesMatches) {
        unlockable = entry->currentGardenIsOfType.id == 1;
        break;
      }
      if (entry->type == kReqSpeciesIs) {
        speciesMatches = entry->selfIsOfTag.tag == tag;
      }
    }
  }
  --unit->refCount;
  return unlockable ? 1u : 0u;
}
DETIP_NATIVE(sub_824DBC48, gardenBudgetCanUnlockSpecies);

// gardenBudgetAddTag(tag, tagClass): one more of tag in the garden. The first of a tag adds the memory its stats
// asset takes (assetDbPackageManagerGetMemoryToFree on its aid) and counts a new tag of its class; every one adds its
// counts, the budget asset's cost of the tag and the costs of its class, and brings the occupancy up to date unless a
// trap area or Langston's shop shows.
void gardenBudgetAddTag(int32_t tag, int32_t tagClass) {
  const int32_t inSubGardenOrLangston = gardenBudgetIsInSubGardenOrLangston();
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  const uint32_t* tagCosts = budget->budgetData->costs.data();
  uint32_t& tagCount = budget::PerTag().counts[tag];
  if (tagCount == 0) {
    uint8_t aid[asset::kAidSize];
    char name[stats::kAidTextSize];
    stats::statsCommonGetStatsAidFromTag(tag, name);
    asset::statsCommonGetStatsAidFromTag(name, aid);
    uint32_t* physical = &budget::PerTag().physical[tag];
    uint32_t* virtualMemory = &budget::PerTag().virtualMemory[tag];
    // Stage 1 passes physical then virtual by position; the native names them virtual then physical.
    asset::assetDbPackageManagerGetMemoryToFree(aid, physical, virtualMemory);
    budget->totalPhysical += *physical;
    budget->totalVirtual += *virtualMemory;
    budget->typeTagCounts[tagClass] += 1;
  }
  tagCount += 1;
  CountTag(budget, tag, tagClass, 1u, inSubGardenOrLangston);
  budget->typeCounts[tagClass] += 1;
  const gardenBudgetCost_s& cost = budget->costs->classes[tagClass];
  budget->totalTagCost += tagCosts[tag];
  budget->totalPhysical += cost.memory;
  budget->occupancyDirty = 1;
  budget->totalCosts = cost.cost + cost.memory + budget->totalCosts;
  if (gardenBudgetIsSubGardenOrLangstonShowing() == 0) {
    meUpdateOccupancyLevels();
  }
  budget::LedgerTagAdded(tag, tagClass);  // native only: the points ledger (game/budget)
}
DETIP_NATIVE(sub_824DCCA8, gardenBudgetAddTag);

// gardenBudgetRemoveTag(tag, tagClass): AddTag undone; the last of a tag takes off its stats asset's memory and its
// class's count of tags. The occupancy is brought up to date (unless a trap area or Langston's shop shows, which meUpdateOccupancyLevels
// tests itself).
void gardenBudgetRemoveTag(int32_t tag, int32_t tagClass) {
  const int32_t inSubGardenOrLangston = gardenBudgetIsInSubGardenOrLangston();
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  const uint32_t* tagCosts = budget->budgetData->costs.data();
  uint32_t& tagCount = budget::PerTag().counts[tag];
  tagCount -= 1;
  CountTag(budget, tag, tagClass, 0xFFFFFFFFu, inSubGardenOrLangston);
  budget->typeCounts[tagClass] -= 1;
  const gardenBudgetCost_s& cost = budget->costs->classes[tagClass];
  budget->totalTagCost -= tagCosts[tag];
  const uint32_t physical = budget->totalPhysical - cost.memory;
  budget->totalPhysical = physical;
  budget->totalCosts = budget->totalCosts - cost.cost - cost.memory;
  if (tagCount == 0) {
    budget->totalPhysical = physical - budget::PerTag().physical[tag];
    budget->totalVirtual -= budget::PerTag().virtualMemory[tag];
    budget->typeTagCounts[tagClass] -= 1;
  }
  budget->occupancyDirty = 1;
  meUpdateOccupancyLevels();
  budget::LedgerTagRemoved(tag, tagClass);  // native only: the points ledger (game/budget)
}
DETIP_NATIVE(sub_824DCEE8, gardenBudgetRemoveTag);

// meUpdateOccupancyLevels(): unless a trap area or Langston's shop shows, the three occupancy levels worked out (the budget asset's cost
// against the memory allowed, the costs scaled, the tags' memory against it plus the memory over the 64 MB mark) and
// the highest kept, with which one it is, held under 0.995.
void meUpdateOccupancyLevels() {
  if (gardenBudgetIsSubGardenOrLangstonShowing() != 0) {
    return;
  }
  gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  const uint32_t allowed = budget->memoryLimit - kMemoryReserved;
  budget->occupancyDirty = 0;
  const uint32_t free = kAddressRange - budget->audioInUse - budget->memoryInUse;
  budget->occupancyCost = static_cast<float>(budget->totalTagCost) / static_cast<float>(allowed);
  budget->memoryOver = free < kMemoryMark ? 0u : free - kMemoryMark;
  budget->occupancyKind = kKindMemory;
  budget->occupancyCosts = static_cast<float>(budget->totalCosts) * kCostsScale;
  const uint32_t tags = budget->totalVirtual + budget->totalPhysical;
  budget->occupancyMemory = static_cast<float>(tags) / static_cast<float>(budget->memoryOver + tags);
  float highest = 0.0f;
  if (budget->occupancyMemory > highest) {
    highest = budget->occupancyMemory;
    budget->occupancyKind = kKindMemory;
  }
  if (budget->occupancyCost > highest) {
    highest = budget->occupancyCost;
    budget->occupancyKind = kKindCost;
  }
  if (budget->occupancyCosts > highest) {
    highest = budget->occupancyCosts;
    budget->occupancyKind = kKindCosts;
  }
  budget->occupancyLevel = std::min(highest, kHighestLevel);
}
DETIP_NATIVE(sub_824DD0D8, meUpdateOccupancyLevels);

// gardenBudgetGetTagShare(tag) (name proposed; the journal's space page shows it): the share in percent of the highest
// occupancy level the tags of tag take, times the share scale. By the level's kind: the memory, the budget asset's
// cost, or the costs of the tag's class; 0 times the scale for any other kind.
float gardenBudgetGetTagShare(int32_t tag) {
  const uint32_t tagClass = static_cast<uint32_t>(::detip::native::support::supportPinataTagClassify(tag));
  const gardenBudgetWorkspace_s* budget = gardenBudgetGet();
  const uint32_t kind = budget->occupancyKind;
  const float scale = budget->occupancyScale;
  const uint32_t count = budget::PerTag().counts[tag];
  if (kind == kKindMemory) {
    const gardenBudgetCost_s& cost = budget->costs->classes[tagClass];
    const uint32_t total = budget->memoryOver + budget->totalVirtual + budget->totalPhysical;
    const uint32_t taken = cost.memory * count + budget::PerTag().virtualMemory[tag] + budget::PerTag().physical[tag];
    return scale * (static_cast<float>(taken) * kPercent / static_cast<float>(total));
  }
  if (kind == kKindCost) {
    const uint32_t allowed = budget->memoryLimit - kMemoryReserved;
    const float tagCost = static_cast<float>(budget->budgetData->costs[tag]);
    return scale * (tagCost * static_cast<float>(count) / static_cast<float>(allowed) * kPercent);
  }
  if (kind == kKindCosts) {
    const gardenBudgetCost_s& cost = budget->costs->classes[tagClass];
    const float costs = static_cast<float>(cost.memory + cost.cost);
    return scale * (costs * static_cast<float>(count) * kCostsScale * kPercent);
  }
  return scale * 0.0f;
}
DETIP_NATIVE(sub_824DD2A0, gardenBudgetGetTagShare);

// gardenBudgetGetIsItemAvailable(item, refusedTag) (name proposed; the config hooks it as
// rex_gardenBudgetGetIsTagAvailable): whether the tag an item stands for fits the garden, and for a plant its second
// tag (budget::CheckItem, game/budget/budget_rules.cpp has the rules). A refusal is recorded for the tag won't fit
// message and the refused tag written to refusedTag (when given); 1 when it fits.
int32_t gardenBudgetGetIsItemAvailable(int32_t item, int32_t* refusedTag) {
  return budget::CheckItem(item, refusedTag);
}
DETIP_NATIVE(rex_gardenBudgetGetIsTagAvailable_824DC840, gardenBudgetGetIsItemAvailable);

// gardenBudgetGetIsTagAvailableEx(tag, limitTag): the name other modules' pending headers give the item check.
int32_t gardenBudgetGetIsTagAvailableEx(int32_t tag, int32_t* limitTag) {
  return gardenBudgetGetIsItemAvailable(tag, limitTag);
}

}  // namespace detip::native::garden
