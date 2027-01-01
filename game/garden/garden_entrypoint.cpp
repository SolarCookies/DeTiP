// garden_entrypoint, native: where visitors come into the garden (stage 1 game/garden/garden_entrypoint.cpp): each
// species' entry point asset, its peek and walkthrough markers and the spawn points it allows; and the character's
// line when a tag won't fit the garden's budget.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/garden/garden.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/garden/garden_items_pending.h"
#include "game/garden/garden_support.h"
#include "game/player/player.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::garden {

using namespace support;

namespace {

constexpr uint32_t kSpawnPoints = 256;

// The ways an entry point is asked for: through the peek marker (1), the walkthrough entry marker (2), any return hub
// (3), or any entry hub with the flag asked for (or whose player stat is met).
constexpr int32_t kEntryPeek = 1;
constexpr int32_t kEntryWalkthrough = 2;
constexpr int32_t kEntryReturn = 3;

// The auto player stat a spawn point's stat is asked through.
constexpr uint32_t kQueryAutoPlayerStat = 29;

// The character event table the tag won't fit lines are in, and its lines.
constexpr uint32_t kTagWontFitTable = 383;
constexpr uint32_t kLineNone = 0;
constexpr uint32_t kLineClass0 = 211;
constexpr uint32_t kLineClass5 = 212;
constexpr uint32_t kLineClass6 = 213;
constexpr uint32_t kLineClass36 = 214;
constexpr uint32_t kLineClass17 = 215;
constexpr uint32_t kLineFull = 216;
constexpr uint32_t kLineClass24 = 217;
constexpr uint32_t kLineClass28 = 218;
constexpr uint32_t kLineClass25 = 219;
constexpr uint32_t kLineNoMemory = 220;
constexpr uint32_t kLineClass42 = 221;
constexpr uint32_t kLineGates = 222;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The line for a class that is full: its own for some classes, the general one for the rest.
uint32_t ClassFullLine(int32_t tagClass) {
  switch (tagClass) {
    case 0:
      return kLineClass0;
    case 5:
      return kLineClass5;
    case 6:
      return kLineClass6;
    case 13:
      return kLineGates;
    case 17:
      return kLineClass17;
    case 24:
      return kLineClass24;
    case 25:
      return kLineClass25;
    case 28:
      return kLineClass28;
    case 36:
      return kLineClass36;
    case 42:
      return kLineClass42;
    default:
      return kLineFull;
  }
}

// The line for the other refusals of a plant or a tag of class 36, the general one for the rest.
uint32_t PlantFullLine(int32_t tagClass) {
  if (tagClass == 5) {
    return kLineClass5;
  }
  return tagClass == 36 ? kLineClass36 : kLineFull;
}

// The line for the budget's last refusal (gardenBudgetGetIsItemAvailable's messages 1 to 10); none for the others.
uint32_t TagWontFitLine(int32_t tagClass) {
  switch (gardenBudgetGet()->refusedMessage) {
    case 1:
    case 4:
      return kLineNoMemory;
    case 2:
      return ClassFullLine(tagClass);
    case 3:
    case 6:
    case 7:
      return PlantFullLine(tagClass);
    case 5:
      return kLineGates;
    case 8:
    case 9:
    case 10:
      return kLineFull;
    default:
      return kLineNone;
  }
}

// Whether a spawn point's player stat is met (the active player asked; with the just for fun mode on, or no stat, any
// is).
bool SpawnPointStatMet(int32_t stat) {
  if (stat == kEntryPointOpen || player::playerGetWorkspace()->justForFunFlag != 0) {
    return true;
  }
  return ::detip::native::support::supportPinataMsg_Send_QueryAutoPlayerStat(kQueryAutoPlayerStat, stat, player::playerInstGetCurrentPlayer()) != 0;
}

// The spawn points of an entry point asset marked in mask (256 bytes): the return ones, or those with the second flag
// (secondFlag asked for) or else the first (firstFlag), or else those whose player stat is met. Returns whether a
// flagged spawn point was found.
bool MarkSpawnPoints(const gardenEntryPointAsset_s& asset, uint8_t* mask, bool returns, int32_t firstFlag, int32_t secondFlag) {
  if (returns) {
    for (const uint32_t marker : asset.returns) {
      if (marker < kSpawnPoints) {
        mask[marker] = 1;
      }
    }
    return false;
  }
  bool found = false;
  for (const gardenEntryPointEntry_s& entry : asset.entries) {
    if (secondFlag != 0) {
      if (entry.secondFlag == 0 || entry.markerId >= kSpawnPoints) {
        continue;
      }
      found = true;
    } else if (firstFlag != 0) {
      if (entry.firstFlag == 0 || entry.markerId >= kSpawnPoints) {
        continue;
      }
      found = true;
    } else {
      if (!SpawnPointStatMet(entry.stat)) {
        continue;
      }
      if (entry.markerId >= kSpawnPoints) {
        continue;
      }
    }
    mask[entry.markerId] = 1;
  }
  return found;
}

}  // namespace

// gardenBudgetSendTagWontFitEvent(tag, tagClass): the character says why the tag won't fit (the line for the budget's
// last refusal and the tag's class), with the tag's name as the line's argument.
//
// Retail quirk: without a stats asset the original lowers the word at guest address 8; natively nothing is lowered.
void gardenBudgetSendTagWontFitEvent(int32_t tag, int32_t tagClass) {
  const uint32_t line = TagWontFitLine(tagClass);
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
  const char16_t* name = pinataobj::pinataobjGetLocNameOfStats(stats != nullptr ? stats->common.get() : nullptr);
  if (stats != nullptr) {
    --stats->refCount;
  }
  const int32_t length = libcmt::lstrlenW(name);
  ui::uiLocTextArgListAddTextArg(args, name, static_cast<uint32_t>(length + 1));
  game::gameEventSendCharacterFromTableEx(kTagWontFitTable, line, kNone, 0u, 0u, 0u, 0u, 0u, args, 0u, 0u, 0u, 0u, kNone, 0u, kNone);
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_824DDF20, gardenBudgetSendTagWontFitEvent);

// gardenEntryPointGetUnusedEntryPoint(garden, tag, mode, firstFlag, outPos, outHub, type, found, secondFlag): an unused
// spawn point for the species, among those its entry point asset allows (the peek marker's, the walkthrough entry
// marker's, the return hubs, or the entry hubs with the flag asked for or whose player stat is met), from
// gardenWayPointsGetUnusedSpawnPoint. 0 without the asset, or when the first flag is asked for and no spawn point with
// a flag is found.
//
// Retail quirk: the original marks the peek or walkthrough marker's spawn point without a range check, past its 256
// byte mask for a marker of 256 or more; natively such a marker marks nothing.
uint32_t gardenEntryPointGetUnusedEntryPoint(gardenMain_s* garden, int32_t tag, int32_t mode, int32_t firstFlag, ml::mlVec* outPos, int32_t* outHub, uint32_t type, Ptr<ds::dsHandleUnit_s>* found, int32_t secondFlag) {
  uint8_t aid[asset::kAidSize];
  uint8_t mask[kSpawnPoints];
  meFindEntryPointAsset(aid, tag);
  const auto* data = static_cast<const gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  if (data == nullptr) {
    return 0;
  }
  std::memset(mask, 0, sizeof(mask));
  if (mode == kEntryPeek || mode == kEntryWalkthrough) {
    if (!data->peekWalkthroughs.empty()) {
      const gardenEntryPointPeekWalkthrough_s& markers = data->peekWalkthroughs.front();
      const uint32_t marker = mode == kEntryPeek ? markers.peekMarkerId : markers.walkFromId;
      if (marker < kSpawnPoints) {
        mask[marker] = 1;
      }
    }
  } else {
    const bool flagged = MarkSpawnPoints(*data, mask, mode == kEntryReturn, firstFlag, secondFlag);
    if (mode != kEntryReturn && firstFlag != 0 && !flagged) {
      asset::assetManCloseData(data);
      return 0;
    }
  }
  asset::assetManCloseData(data);
  return static_cast<uint32_t>(gardenWayPointsGetUnusedSpawnPoint(garden, mask, outPos, outHub, type, tag, found));
}
DETIP_NATIVE(sub_824DE188, gardenEntryPointGetUnusedEntryPoint);

// gardenEntryPointGetPeekWalkthroughMarkers(tag, peekMarker, walkthroughEntryMarker, walkthroughExitMarker): the peek
// and walkthrough exit markers of the species' entry point (the entry marker is not asked for, as in the original). 0
// without the asset.
int32_t gardenEntryPointGetPeekWalkthroughMarkers(int32_t tag, int32_t* peekMarker, [[maybe_unused]] int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker) {
  uint8_t aid[asset::kAidSize];
  meFindEntryPointAsset(aid, tag);
  const auto* data = static_cast<const gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  if (data == nullptr) {
    return 0;
  }
  const int32_t found = meGetPeekWalkthroughMarkers(data, peekMarker, nullptr, walkthroughExitMarker);
  asset::assetManCloseData(data);
  return found;
}
DETIP_NATIVE(sub_824DE3E8, gardenEntryPointGetPeekWalkthroughMarkers);

// meGetPeekWalkthroughMarkers(asset, peekMarker, walkthroughEntryMarker, walkthroughExitMarker): the markers of the
// asset's first peek and walkthrough record into those given. 0 without one.
int32_t meGetPeekWalkthroughMarkers(const gardenEntryPointAsset_s* asset, int32_t* peekMarker, int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker) {
  if (asset->peekWalkthroughs.empty()) {
    return 0;
  }
  const gardenEntryPointPeekWalkthrough_s& markers = asset->peekWalkthroughs.front();
  if (peekMarker != nullptr) {
    *peekMarker = static_cast<int32_t>(markers.peekMarkerId);
  }
  if (walkthroughEntryMarker != nullptr) {
    *walkthroughEntryMarker = static_cast<int32_t>(markers.walkFromId);
  }
  if (walkthroughExitMarker != nullptr) {
    *walkthroughExitMarker = static_cast<int32_t>(markers.walkToId);
  }
  return 1;
}
DETIP_NATIVE(sub_824DE468, meGetPeekWalkthroughMarkers);

// meFindEntryPointAsset(entryAsset, tag): the species' entry point asset id, from its stats (let go of after).
//
// Retail quirk: a species without stats reads its id from guest address 0x300 and lowers the word at guest address 8;
// natively its id is cleared (no asset) and nothing is lowered.
void meFindEntryPointAsset(uint8_t* entryAsset, int32_t tag) {
  stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
  if (stats == nullptr) {
    std::memset(entryAsset, 0, asset::kAidSize);
    return;
  }
  const uint8_t* source = stats::statsCommonGetEntryPointAid(stats->common);
  if (entryAsset != source) {
    std::memcpy(entryAsset, source, asset::kAidSize);
  }
  --stats->refCount;
}
DETIP_NATIVE(sub_824DE4F0, meFindEntryPointAsset);

}  // namespace detip::native::garden
