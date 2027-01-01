// table_animalimpact, native: how pinatas react to being poked and hit with the spade, copied from the animal impact
// asset, and the reads the animal's impact and feelings code make of it.

#include "game/table/table.h"

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kAnimalImpactName = "tableanimalanimalimpact";

// The chances an entry outside the table reads natively (the original read whatever followed the table).
constexpr tableAnimalImpactChances_s kNoChances = {};

}  // namespace

// tableAnimalImpactInit(table): table becomes a copy of the animal impact asset (a tableAnimalImpactAsset_s), part by
// part, each after its part mark; the asset is closed.
void tableAnimalImpactInit(tableAnimalImpact_s* table) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kAnimalImpactName, aid);
  const auto* const asset = static_cast<const tableAnimalImpactAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  table->pokeMark = kAnimalImpactPartMark;
  table->normalMark = kAnimalImpactPartMark;
  table->angryMark = kAnimalImpactPartMark;
  table->injuredMark = kAnimalImpactPartMark;
  if (asset == nullptr) {
    return;
  }
  for (uint32_t level = 0; level < kAnimalImpactPokes; ++level) {
    table->pokes[level] = asset->pokes[level];
  }
  for (uint32_t entry = 0; entry < kAnimalImpactEntries; ++entry) {
    table->normal[entry] = asset->entries[entry].normal;
    table->angry[entry] = asset->entries[entry].angry;
    table->injured[entry] = asset->entries[entry].injured;
  }
  assetManCloseData(asset);
}
DETIP_NATIVE(sub_825A7050, tableAnimalImpactInit);

// tableAnimalImpactGetPokesRequired(impact, aggression): the spade pokes an angry wild animal of the aggression level
// takes (the original's word at aggression from the table's start: level 1 is the first poke, level 0 the part mark).
// The level is 1 to 10 (pinataactorStatsGetAggressionLevel); outside the table natively none. Inlined in the original.
uint32_t tableAnimalImpactGetPokesRequired(const tableAnimalImpact_s* impact, int32_t aggression) {
  if (aggression == 0) {
    return impact->pokeMark;
  }
  if (aggression < 0 || static_cast<uint32_t>(aggression) > kAnimalImpactPokes) {
    return 0;
  }
  return impact->pokes[aggression - 1];
}

// tableAnimalImpactGetNormalChances(impact, entry) and tableAnimalImpactGetAngryChances(impact, entry): the chances of
// a hit's reactions at entry (strength * 10 + size - 11) on a calm or an angry animal. Inlined in the original.
const tableAnimalImpactChances_s* tableAnimalImpactGetNormalChances(const tableAnimalImpact_s* impact, int32_t entry) {
  if (entry < 0 || static_cast<uint32_t>(entry) >= kAnimalImpactEntries) {
    return &kNoChances;
  }
  return &impact->normal[entry];
}

const tableAnimalImpactChances_s* tableAnimalImpactGetAngryChances(const tableAnimalImpact_s* impact, int32_t entry) {
  if (entry < 0 || static_cast<uint32_t>(entry) >= kAnimalImpactEntries) {
    return &kNoChances;
  }
  return &impact->angry[entry];
}

}  // namespace detip::native::table
