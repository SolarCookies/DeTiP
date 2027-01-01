// traps_manager_autotraptable, native: the auto trap table (stage 1 game/traps_manager_autotraptable.cpp), which pinata
// an automatic trap of a sub garden catches. Each entry names a pinata tag, the scene it is caught in and its weight for
// each of the three trap kinds; a catch picks one by weight among the pinatas that could visit, a pinata that likes the
// trap's bait weighing more.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/generator2/generator2.h"
#include "game/generator2/generator2_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/traps_manager/traps_manager.h"
#include "game/traps_manager/traps_manager_pending.h"

namespace detip::native::traps {

namespace {

constexpr uint32_t kChoiceAlloc = 10;
constexpr int32_t kTrapKindA = 2189;
constexpr int32_t kTrapKindB = 2190;
constexpr int32_t kTrapKindC = 2191;
constexpr uint32_t kRequirementVisit = 19;  // the requirement index a visit of the sub garden asks
constexpr uint32_t kAutoStatSeen = 1;       // the auto player stat of a species the player has seen

constexpr float kRoomMargin = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1, 0x8215C720

// Whether the pinata of tag can be chosen: its visit requirement met in the garden, room for it there, in the just for
// fun mode (for an animal) a just for fun variant of its requirement 5, and the player has seen the species.
bool CanBeChosen(const app::appScene_s* gardenScene, int32_t tag) {
  if (requirements::requirementsMetFromTag(garden::gardenMainGetGarden(), tag, kRequirementVisit, nullptr, nullptr) == 0) {
    return false;
  }
  generator2::generator2ActiveList_s* const visitors = gardenScene->game->generator->activeList;
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (generator2::generator2ActiveListCanVisitAt(garden, visitors, tag, kRoomMargin) == 0) {
    return false;
  }
  if (player::playerGetWorkspace()->justForFunFlag != 0 && support::supportPinataTagClassify(tag) == 0) {
    requirements::requirementsManagerUnit_s* const unit = requirements::requirementsManagerOpen(tag);
    if (unit == nullptr) {
      return false;
    }
    const bool hasVariant = unit->justForFun5 != nullptr;
    --unit->refCount;
    if (!hasVariant) {
      return false;
    }
  }
  return support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatSeen, tag, player::playerInstGetCurrentPlayer()) != 0;
}

}  // namespace

// trapsManagerAutoTrapTableInit(aid, table): the table filled from the asset's entries (a trapsManagerAutoTrapTable_s)
// whose tag is usable. An unusable tag does not step past its entry, so every later entry tests that one again (as the
// original does).
void trapsManagerAutoTrapTableInit(const char* aid, ds::dsList2_s* table) {
  const auto* const data = static_cast<const trapsManagerAutoTrapTable_s*>(asset::assetManOpen(aid));
  uint32_t count = data != nullptr ? static_cast<uint32_t>(data->rows.size()) : 0u;
  ds::dsList2ConstructX(table, static_cast<int32_t>(sizeof(trapsManagerAutoTrapEntry_s)), static_cast<int32_t>(count), 0);
  size_t source = 0;
  for (; count != 0; --count) {
    if (support::supportPinataTagIsUsable(data->rows[source].tag) == 0) {
      continue;
    }
    void* const entry = ds::dsList2Insert(table);
    std::memcpy(entry, &data->rows[source], sizeof(trapsManagerAutoTrapEntry_s));
    ++source;
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
}
DETIP_NATIVE(sub_825A9348, trapsManagerAutoTrapTableInit);

// trapsManagerAutoTrapTableCatchMeAnAnimal(table, sceneId, trapTag, bait): the tag of the pinata the trap catches,
// picked by weight among those meFindAnimalsToChooseFrom offers; 1 when none is offered. The weight of the pinatas left
// out is shared among the rest, the bait bonus among those that like the bait.
int32_t trapsManagerAutoTrapTableCatchMeAnAnimal(ds::dsList2_s* table, int32_t sceneId, int32_t trapTag, int32_t bait) {
  ds::dsList2_s choices;
  uint32_t skipped = 0;
  int32_t liking = 0;
  int32_t caught = 1;
  ds::dsList2ConstructX(&choices, static_cast<int32_t>(sizeof(trapsManagerChoice_s)), kChoiceAlloc, 0);
  meFindAnimalsToChooseFrom(table, sceneId, trapTag, bait, &choices, &skipped, &liking);
  const uint32_t count = choices.listSize;
  if (count != 0) {
    const int32_t spare = static_cast<int32_t>(skipped);
    auto* const first = reinterpret_cast<trapsManagerChoice_s*>(choices.base.get());
    auto* const end = reinterpret_cast<trapsManagerChoice_s*>(choices.top.get());
    const int32_t likers = liking;
    if ((spare > 0 || likers > 0) && first < end) {
      const uint32_t share = static_cast<uint32_t>(spare) / count;
      for (trapsManagerChoice_s* choice = first; choice < end; ++choice) {
        const uint32_t weight = choice->weight + share;
        choice->weight = weight;
        if (likers > 0 && choice->likesBait != 0) {
          choice->weight = static_cast<uint32_t>(trapsManagerGetWorkspace()->baitBonus / likers) + weight;
        }
      }
    }
    trapsManagerChoice_s* previous = nullptr;
    for (trapsManagerChoice_s* choice = first; choice < end; ++choice) {
      if (previous != nullptr) {
        choice->weight += previous->weight;
      }
      previous = choice;
    }
    caught = meAdjustWeights(&choices);
  }
  ds::dsList2Destruct(&choices);
  return caught;
}
DETIP_NATIVE(sub_825A9468, trapsManagerAutoTrapTableCatchMeAnAnimal);

// meFindAnimalsToChooseFrom(table, sceneId, trapTag, bait, choices, skipped, liking): every entry of the table for the
// scene offered as a choice (its weight for the trap kind, its tag, whether it likes the bait) when its pinata can be
// chosen; *liking counts the choices that like the bait, *skipped adds up the weight of the entries left out.
void meFindAnimalsToChooseFrom(ds::dsList2_s* table, int32_t sceneId, int32_t trapTag, int32_t bait, ds::dsList2_s* choices, uint32_t* skipped, int32_t* liking) {
  *skipped = 0;
  *liking = 0;
  const app::appScene_s* const gardenScene = garden::gardenMainGetTopMostGardenScene();
  const auto* const end = reinterpret_cast<const trapsManagerAutoTrapEntry_s*>(table->top.get());
  for (const auto* entry = reinterpret_cast<const trapsManagerAutoTrapEntry_s*>(table->base.get()); entry < end; ++entry) {
    if (entry->sceneId != sceneId) {
      continue;
    }
    uint32_t weight = 0;
    if (trapTag == kTrapKindA) {
      weight = entry->weight[0];
    } else if (trapTag == kTrapKindB) {
      weight = entry->weight[1];
    } else if (trapTag == kTrapKindC) {
      weight = entry->weight[2];
    }
    const int32_t tag = entry->tag;
    if (!CanBeChosen(gardenScene, tag)) {
      *skipped += weight;
      continue;
    }
    auto* const choice = static_cast<trapsManagerChoice_s*>(ds::dsList2Insert(choices));
    choice->weight = weight;
    choice->tag = tag;
    const uint32_t likes = static_cast<uint32_t>(support::supportPinataTagDoesAnimalLikeBait(tag, bait));
    choice->likesBait = likes;
    if (likes != 0) {
      ++*liking;
    }
  }
}
DETIP_NATIVE(sub_825A95B0, meFindAnimalsToChooseFrom);

// meAdjustWeights(choices): the tag of the first choice whose running weight reaches a roll of 1 to 100; 1 when none
// does.
int32_t meAdjustWeights(ds::dsList2_s* choices) {
  uint32_t* const seed = ml::mlRndGetGlobalPtr();
  const float random = ml::mlRndInstStepOneToTwo(seed);
  const auto* const end = reinterpret_cast<const trapsManagerChoice_s*>(choices->top.get());
  const int32_t roll = static_cast<int32_t>((random - 1.0f) * 100.0f + 1.0f);
  for (const auto* choice = reinterpret_cast<const trapsManagerChoice_s*>(choices->base.get()); choice < end; ++choice) {
    if (roll <= static_cast<int32_t>(choice->weight)) {
      return choice->tag;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_825A9788, meAdjustWeights);

}  // namespace detip::native::traps
