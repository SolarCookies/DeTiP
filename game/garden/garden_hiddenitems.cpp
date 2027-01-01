// garden_hiddenitems, native: the items hidden in the garden's ground for the player to dig up (stage 1
// game/garden/garden_hiddenitems.cpp): placing a batch, digging near a point or in a cursor's area, what a dug item
// gives, and the save.

#include <cmath>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/garden/garden.h"
#include "game/garden/garden_items_pending.h"
#include "game/garden/garden_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_rnd.h"
#include "game/scene/scene_sfx.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_sweet.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The hidden items asset's record is gardenHiddenItemsParams_s (garden_types.h).
constexpr const char* kHiddenItemsAssetName = "gardenHiddenItemsParams";  // 821378A4

// The ground an item must not be placed on (two diggable surface types within the item radius), and the tries an item
// gets.
constexpr uint32_t kBlockedTypeA = 675;
constexpr uint32_t kBlockedTypeB = 674;
constexpr int32_t kPlacementTries = 5;

constexpr float kFlat = 0.0f;        // 8215C724
constexpr float kNoDistance = 0.0f;  // 8215C724
constexpr float kDigVolume = 0.6f;   // 820CC430
constexpr float kDigRadius = 0.1f;   // 8215C720

// The booty a dug item gives past the cash chances, by the chance it falls under, and the one past every chance; the
// radius it is scattered in.
constexpr int32_t kBootyChanceA = 1353;
constexpr int32_t kBootyChanceB = 1370;
constexpr int32_t kBootyChanceC = 1371;
constexpr int32_t kBootyChanceD = 705;
constexpr int32_t kBootyOtherwise = 1355;
constexpr float kBootyRadius = 10.0f;  // 8210A9F4

// The cash chances (the first three) and the booty chances after them.
constexpr uint32_t kCashChances = 3;
constexpr uint32_t kFirstBootyChance = 3;

// The save's names and node types.
constexpr const char* kNamePos = "pos";                 // 8210E55C
constexpr const char* kNameHidden = "active";           // 8210B864
constexpr const char* kNameDimension = "dimension";     // 821378BC
constexpr const char* kNameMaxItems = "maxItems";       // 821378C8
constexpr const char* kNameNumItems = "numItems";       // 82132BE0
constexpr const char* kNameItems = "items";             // 821378D4
constexpr const char* kNameItemRadius = "itemRadius";   // 821378DC
constexpr const char* kNameChance = "chance";           // 821378E8
constexpr const char* kNameCashAmount = "cashAmount";   // 821378F0
constexpr const char* kNameSmall = "small";             // 821378FC
constexpr const char* kNameMedium = "medium";           // 82137904
constexpr const char* kNameLarge = "large";             // 8213790C
constexpr uint32_t kTypeIdItem = static_cast<uint32_t>(-30533);
constexpr uint32_t kTypeIdCashAmount = 19;

// The still hidden item nearest pos within radius (and nearer than the search radius), or -1, and its distance in
// best (the search radius when none).
int32_t NearestItem(const gardenHiddenItemsWorkspace_s* hidden, const ml::mlVec* pos, float radius, float* best) {
  *best = hidden->searchRadius;
  int32_t nearest = -1;
  const int32_t count = hidden->batchSize;
  for (int32_t index = 0; index < count; ++index) {
    const gardenHiddenItemsItem_s& item = hidden->items[index];
    if (item.hidden == 0) {
      continue;
    }
    const float distance = DistanceXZ(*pos, item.pos);
    if (distance > radius || !(distance < *best)) {
      continue;
    }
    *best = distance;
    nearest = index;
  }
  return nearest;
}

// The dig sound played at no position.
void PlayDigSound(app::appScene_s* scene, const gardenHiddenItemsWorkspace_s* hidden) {
  const uint32_t token = audio::audioCueIdGetToken(hidden->digSound);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kDigVolume);
}

}  // namespace

// gardenHiddenItemsGenerateNewBatchOfItems(garden): on the host (or a single player), the old batch freed and a new one
// of batchSize items placed at random within the search radius of the centre, up to five tries each, where the scene's
// diggable surface has neither blocking type within the item radius; the items placed are counted, and the batch sent.
void gardenHiddenItemsGenerateNewBatchOfItems(gardenMain_s* garden) {
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  gardenHiddenItemsWorkspace_s* hidden = &garden->hiddenItems;
  if (hidden->items != nullptr) {
    gl::glMemFree(hidden->items);
    hidden->items = nullptr;
    hidden->numItems = 0;
  }
  const diggablesurface::diggablesurfaceInst_s* surface = SceneSurface(garden->scene);
  if (surface == nullptr) {
    return;
  }
  gardenHiddenItemsItem_s* items = static_cast<gardenHiddenItemsItem_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(hidden->batchSize) * static_cast<uint32_t>(sizeof(gardenHiddenItemsItem_s))));
  const float radius = hidden->searchRadius;
  const ml::mlVec high = {radius, kFlat, radius};
  const ml::mlVec low = {-radius, kFlat, -radius};
  hidden->items = items;
  for (int32_t index = 0; index < hidden->batchSize; ++index) {
    gardenHiddenItemsItem_s& placed = hidden->items[index];
    if (placed.hidden != 0) {
      continue;
    }
    for (int32_t tries = 0; tries < kPlacementTries; ++tries) {
      ml::mlVecRndInBox(&placed.pos, &low, &high);
      placed.hidden = diggablesurface::diggablesurfaceInstGetIsAnyOfRadiusOfType(surface, &placed.pos, hidden->itemRadius, kBlockedTypeA) == 0 ? 1u : 0u;
      if (placed.hidden != 0) {
        placed.hidden = diggablesurface::diggablesurfaceInstGetIsAnyOfRadiusOfType(surface, &placed.pos, hidden->itemRadius, kBlockedTypeB) == 0 ? 1u : 0u;
      }
      if (placed.hidden != 0) {
        ++hidden->numItems;
        break;
      }
    }
  }
  gardenHiddenItemsNetSyncSendBatchOfItems(nullptr, hidden, 0u);
}
DETIP_NATIVE(sub_824DF8B0, gardenHiddenItemsGenerateNewBatchOfItems);

// gardenHiddenItemsConstruct(garden): no items yet, the settings from the hidden items asset; the host (or a single
// player) places the first batch, inside the garden by the item radius.
void gardenHiddenItemsConstruct(gardenMain_s* garden) {
  gardenHiddenItemsWorkspace_s* hidden = &garden->hiddenItems;
  hidden->items = nullptr;
  hidden->numItems = 0;
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(kHiddenItemsAssetName, aid);
  const gardenHiddenItemsParams_s* params = static_cast<const gardenHiddenItemsParams_s*>(asset::assetManOpen_821D1CD0(aid));
  hidden->batchSize = params->batchSize;
  hidden->itemRadius = params->itemRadius;
  // The original copies the first six chances in a loop, then the eighth before the seventh.
  for (uint32_t chance = 0; chance < 6; ++chance) {
    hidden->chances[chance] = params->chances[chance];
  }
  hidden->chances[7] = params->chances[7];
  hidden->chances[6] = params->chances[6];
  hidden->cashAmount[0] = params->cashAmount[0];
  hidden->cashAmount[1] = params->cashAmount[1];
  hidden->cashAmount[2] = params->cashAmount[2];
  libcmt::strncpy_s(hidden->digSound, kHiddenItemsDigSoundSize, params->digSound.c_str(), kHiddenItemsDigSoundSize - 1);
  if (live::liveSessionInstIsClient(0u) == 0) {
    hidden->searchRadius = static_cast<float>(garden->gardenHalfWidth) - hidden->itemRadius;
    gardenHiddenItemsGenerateNewBatchOfItems(garden);
  }
  asset::assetManCloseData(params);
}
DETIP_NATIVE(sub_824DF7A8, gardenHiddenItemsConstruct);

// gardenHiddenItemsTryDigNearest(garden, pos, radius, cursor) (name proposed): the hidden item nearest pos within
// radius dug up, with the dig sound. Not on a client box.
void gardenHiddenItemsTryDigNearest(gardenMain_s* garden, const ml::mlVec* pos, float radius, cursor::cursorInst_s* cursor) {
  gardenHiddenItemsWorkspace_s* hidden = &garden->hiddenItems;
  app::appScene_s* scene = garden->scene;
  if (hidden->items == nullptr || hidden->numItems <= 0 || hidden->batchSize <= 0) {
    return;
  }
  float best = 0.0f;
  const int32_t nearest = NearestItem(hidden, pos, radius, &best);
  if (nearest == -1) {
    return;
  }
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  gardenHiddenItemsNotifyDig(scene, hidden, &hidden->items[nearest], cursor, radius);
  PlayDigSound(scene, hidden);
}
DETIP_NATIVE(sub_824DFC20, gardenHiddenItemsTryDigNearest);

// meGetNearestHiddenItemIndex(hidden, pos, radius, distance): the still hidden item nearest pos within radius (and
// within the search radius), or -1, with its distance (the search radius when none; 0 with no items in use) into
// distance when given.
int32_t meGetNearestHiddenItemIndex(const gardenHiddenItemsWorkspace_s* hidden, const ml::mlVec* pos, float radius, float* distance) {
  if (hidden->numItems <= 0) {
    if (distance != nullptr) {
      *distance = kNoDistance;
    }
    return -1;
  }
  float best = 0.0f;
  const int32_t nearest = NearestItem(hidden, pos, radius, &best);
  if (distance != nullptr) {
    *distance = best;
  }
  return nearest;
}
DETIP_NATIVE(sub_824DFE28, meGetNearestHiddenItemIndex);

// gardenHiddenItemsItem_Serialise(stream, item): the position, as a vector structure, and whether it is still hidden.
// Returns 1.
int32_t gardenHiddenItemsItem_Serialise(serialiseStream_s* stream, gardenHiddenItemsItem_s* item) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenHiddenItemsItem_s)));
  serialise::RWStructure(stream, &item->pos, kNamePos, ml::kTypeIdVec, 1u, ml::mlVec_Serialise);
  serialise::RWBool(stream, &item->hidden, kNameHidden);
  return 1;
}
DETIP_NATIVE(sub_824DFED8, gardenHiddenItemsItem_Serialise);

// gardenHiddenItemsDigInArea(garden, cursor, area) (name proposed): every still hidden item inside the cursor area dug
// up (at the dig radius), and the dig sound played once when any was. Not on a client box.
void gardenHiddenItemsDigInArea(gardenMain_s* garden, cursor::cursorInst_s* cursor, cursor::cursorArea_s* area) {
  gardenHiddenItemsWorkspace_s* hidden = &garden->hiddenItems;
  app::appScene_s* scene = garden->scene;
  if (hidden->items == nullptr) {
    return;
  }
  if (live::liveSessionInstIsClient(0u) != 0) {
    return;
  }
  if (!(hidden->batchSize > 0)) {
    return;
  }
  bool dug = false;
  for (int32_t index = 0; index < hidden->batchSize; ++index) {
    gardenHiddenItemsItem_s* item = &hidden->items[index];
    if (item->hidden == 0) {
      continue;
    }
    if (cursor::cursorAreaIsPointInside(area, &item->pos) == 0) {
      continue;
    }
    gardenHiddenItemsNotifyDig(scene, hidden, item, cursor, kDigRadius);
    dug = true;
  }
  if (!dug) {
    return;
  }
  PlayDigSound(scene, hidden);
}
DETIP_NATIVE(sub_824DFD38, gardenHiddenItemsDigInArea);

// gardenHiddenItemsNotifyDig(scene, hidden, item, cursor, radius): an item dug up: no longer hidden, one fewer in use.
// With the cursor's cookie cutter the cutter's cells spawn there; else a random draw against the chances gives a cash
// amount or a booty tag at the item. The removal is sent to the session either way.
void gardenHiddenItemsNotifyDig(app::appScene_s* scene, gardenHiddenItemsWorkspace_s* hidden, gardenHiddenItemsItem_s* item, cursor::cursorInst_s* cursor, float radius) {
  item->hidden = 0;
  --hidden->numItems;
  if (cursor::cursorInstGetCookieCutter(cursor) != 0) {
    cursor::cursorCookieCutterSpawnCells(cursor, &item->pos, radius);
    gardenHiddenItemsNetSyncSendItemRemoved(&item->pos);
    return;
  }
  const float chance = ml::RandomUnit();
  for (uint32_t cash = 0; cash < kCashChances; ++cash) {
    if (chance < hidden->chances[cash]) {
      ::detip::native::support::supportPinataBootyCreateMoneyAtPos(scene, &item->pos, hidden->cashAmount[cash], kBootyRadius);
      gardenHiddenItemsNetSyncSendItemRemoved(&item->pos);
      return;
    }
  }
  int32_t booty = kBootyOtherwise;
  if (chance < hidden->chances[kFirstBootyChance]) {
    booty = kBootyChanceA;
  } else if (chance < hidden->chances[kFirstBootyChance + 1]) {
    booty = kBootyChanceB;
  } else if (chance < hidden->chances[kFirstBootyChance + 2]) {
    booty = kBootyChanceC;
  } else if (chance < hidden->chances[kFirstBootyChance + 3]) {
    booty = kBootyChanceD;
  }
  ::detip::native::support::meCreateBootyAtPos(scene, &item->pos, kBootyRadius, &booty, 1u, 0u, 0u);
  gardenHiddenItemsNetSyncSendItemRemoved(&item->pos);
}
DETIP_NATIVE(sub_824DFA48, gardenHiddenItemsNotifyDig);

// gardenHiddenItemsWorkspace_Serialise(stream, hidden): the search radius, batch size and items in use, the first
// numItems items (in a serialising loop), the item radius, the eight chances (in a loop) and the three cash amounts as
// a structure of their own. Returns 1.
int32_t gardenHiddenItemsWorkspace_Serialise(serialiseStream_s* stream, gardenHiddenItemsWorkspace_s* hidden) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenHiddenItemsWorkspace_s)));
  serialise::RWFloat(stream, &hidden->searchRadius, kNameDimension);
  serialise::RWInt(stream, &hidden->batchSize, kNameMaxItems);
  serialise::RWInt(stream, &hidden->numItems, kNameNumItems);
  if (hidden->items != nullptr) {
    stream->isSerialisingLoop = 1;
    for (int32_t index = 0; index < hidden->numItems; ++index) {
      serialise::RWStructure(stream, &hidden->items[index], kNameItems, kTypeIdItem, 1u, gardenHiddenItemsItem_Serialise);
    }
    stream->isSerialisingLoop = 0;
  }
  serialise::RWFloat(stream, &hidden->itemRadius, kNameItemRadius);
  stream->isSerialisingLoop = 1;
  for (float& chance : hidden->chances) {
    serialise::RWFloat(stream, &chance, kNameChance);
  }
  stream->isSerialisingLoop = 0;
  uint32_t* cash = hidden->cashAmount;
  if (serialise::serialiseStreamRW_BeginStructureX(stream, cash, kNameCashAmount, kTypeIdCashAmount, 0u) == 0) {
    serialise::serialiseStreamRW_Failed(stream, cash, static_cast<uint32_t>(sizeof(hidden->cashAmount)));
    return 1;
  }
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(hidden->cashAmount)));
  serialise::RWInt(stream, &cash[0], kNameSmall);
  serialise::RWInt(stream, &cash[1], kNameMedium);
  serialise::RWInt(stream, &cash[2], kNameLarge);
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return 1;
}
DETIP_NATIVE(sub_824DFFF0, gardenHiddenItemsWorkspace_Serialise);

}  // namespace detip::native::garden
