// entity_scenecontrol_pinata_ruffians_appeartable, native: the ruffians' appear table (which entries of the appear table
// asset cover the player's garden value, and the rolls of how many ruffians of which types come), and the profile shop
// load controller's constructor and tick, which share the source file.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians/entity_scenecontrol_pinata_ruffians_appeartable.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataProfileShopLoad_meInstConstruct(inst): not entered yet. Always 1.
int32_t entitySceneControlPinataProfileShopLoad_meInstConstruct(entitySceneControlPinataProfileShopLoadInst_s* inst) {
  inst->ticks = 0;
  return 1;
}
DETIP_NATIVE(sub_823F69C0, entitySceneControlPinataProfileShopLoad_meInstConstruct);

// entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams(table): the entry of the table covering the
// current player's garden value (from its first value, up to its last or with no end when that is 0), or null.
entitySceneControlPinataRuffiansAppearParams_s* entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams(ds::dsList2_s* table) {
  const player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return nullptr;
  }
  auto* const end = reinterpret_cast<entitySceneControlPinataRuffiansAppearParams_s*>(table->top.get());
  const uint32_t value = player::playerInstGetGardenValue(player);
  for (auto* entry = reinterpret_cast<entitySceneControlPinataRuffiansAppearParams_s*>(table->base.get()); entry < end; ++entry) {
    if (value < entry->record.gardenValueFrom) {
      continue;
    }
    const uint32_t last = entry->record.gardenValueTo;
    if (last == 0 || value <= last) {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_823F6E20, entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams);

// entitySceneControlPinataProfileShopLoad_meEnterShop(inst): on the 60th tick the garden's shop opens for the garden
// scene's cursor (the first of its ui game block), unless its border is up already. The ticks count on.
void entitySceneControlPinataProfileShopLoad_meEnterShop(entitySceneControlPinataProfileShopLoadInst_s* inst) {
  constexpr int32_t kOpenTick = 60;
  constexpr int32_t kGardenSceneId = 1;
  garden::gardenMain_s* const garden = SceneGarden(inst->base.scene);
  if (inst->ticks == kOpenTick && garden::gardenShopGetShopBorder(garden) == 0) {
    asset::assetPackedPrintf("entitySceneControlPinataProfileShopLoad - Entering Shop\n");
    cursor::cursorInst_s* cursor = nullptr;
    const app::appScene_s* const scene = app::appSceneGetSceneById(kGardenSceneId);
    if (scene != nullptr) {
      cursor = scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
    }
    garden::gardenShopOpenShop(garden, cursor, 0, 0, 0xFFFFFFFFu, 0);
  }
  ++inst->ticks;
}
DETIP_NATIVE(sub_823F69D8, entitySceneControlPinataProfileShopLoad_meEnterShop);

// entitySceneControlPinataRuffiansAppearTableGetNumberOfRuffiansToAppear(params): a roll of 1 to 99 against the five
// chances of the entry: how many ruffians appear (1 to 5), 0 when the roll is past them all.
uint32_t entitySceneControlPinataRuffiansAppearTableGetNumberOfRuffiansToAppear(const entitySceneControlPinataRuffiansAppearParams_s* params) {
  const int32_t roll = ruffians::RandomRoll();
  const int32_t* const chances = params->numberChances;
  int32_t total = 0;
  for (uint32_t i = 0; i < 5; ++i) {
    total += chances[i];
    if (roll <= total) {
      return i + 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_823F6BF8, entitySceneControlPinataRuffiansAppearTableGetNumberOfRuffiansToAppear);

// entitySceneControlPinataRuffiansAppearTableInit(aid, list): the appear table asset's records (an
// entitySceneControlPinataRuffiansAppearTable_s) copied into the list, each pointing at its own two chance tables.
void entitySceneControlPinataRuffiansAppearTableInit(const char* aid, ds::dsList2_s* list) {
  const auto* const data = static_cast<const entitySceneControlPinataRuffiansAppearTable_s*>(asset::assetManOpen(aid));
  const uint32_t count = data != nullptr ? static_cast<uint32_t>(data->rows.size()) : 0u;
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(entitySceneControlPinataRuffiansAppearParams_s)), static_cast<int32_t>(count), 0);
  for (uint32_t i = 0; i < count; ++i) {
    auto* const entry = static_cast<entitySceneControlPinataRuffiansAppearParams_s*>(List2AddBlock(list));
    entry->record = data->rows[i];
    entry->numberChances = entry->record.numberChances;
    entry->typeChances = entry->record.typeChances;
  }
  asset::assetManCloseData(data);
}
DETIP_NATIVE(sub_823F6AB0, entitySceneControlPinataRuffiansAppearTableInit);

// entitySceneControlPinataRuffiansAppearTableGetTypeOfRuffiansToAppear(params): a roll of 1 to 99 against the four
// type chances of the entry: the ruffian tag of the first chance it falls in (391, 392, 390, 393), 1 when the roll
// is past them all.
int32_t entitySceneControlPinataRuffiansAppearTableGetTypeOfRuffiansToAppear(const entitySceneControlPinataRuffiansAppearParams_s* params) {
  static constexpr int32_t kTypes[] = {391, 392, 390, 393};
  constexpr int32_t kNoType = 1;
  const int32_t roll = ruffians::RandomRoll();
  const int32_t* const chances = params->typeChances;
  uint32_t total = 0;
  for (uint32_t i = 0; i < 4; ++i) {
    total += static_cast<uint32_t>(chances[i]);
    if (roll <= static_cast<int32_t>(total)) {
      return kTypes[i];
    }
  }
  return kNoType;
}
DETIP_NATIVE(sub_823F6CD0, entitySceneControlPinataRuffiansAppearTableGetTypeOfRuffiansToAppear);

}  // namespace detip::native::entity::scenecontrol
