// table_interruptmethods, native: which handler each pinata strategy runs for each interrupt, unpacked from the
// interrupt method asset.

#include "game/table/table.h"

#include "game/table/table_support.h"
#include "core/native.h"

namespace detip::native::table {

namespace {

constexpr const char* kInterruptMethodName = "interruptmethodtable";

}  // namespace

// meSortList(a, b): the comparison the tables sort their entries by tag with, -1, 0 or 1 (proposed name; the beta
// sorts with its identical meSortPackageInfoList).
int32_t meSortList(const void* a, const void* b) {
  const int32_t first = Read<int32_t>(static_cast<const uint8_t*>(a));
  const int32_t second = Read<int32_t>(static_cast<const uint8_t*>(b));
  if (first < second) {
    return -1;
  }
  if (first > second) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825A8108, meSortList);

// tableInterruptMethodsInit(tablePtr): *tablePtr becomes a new interrupt method table unpacked from its asset (the
// native record tableInterruptMethodsDb_s); the asset is closed. A row's strategy and each definition's next strategy
// are the asset's strategy indices made ids (kInterruptFirstStrategyId on). The rows follow the asset's counts; the
// loader refuses an asset with more than the table holds (9 tables, 189 strategies, 39 interrupts), which the original
// would have written past.
void tableInterruptMethodsInit(Ptr<tableInterruptMethodHandlers_s>* tablePtr) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(kInterruptMethodName, aid);
  const auto* const asset = static_cast<const tableInterruptMethodsDb_s*>(asset::assetManOpen_821D1CD0(aid));
  tableInterruptMethodHandlers_s* const table = static_cast<tableInterruptMethodHandlers_s*>(gl::glMemAlloc(sizeof(tableInterruptMethodHandlers_s)));
  table->numberOfTables = static_cast<int16_t>(asset->tableNames.size());
  table->numberOfStrategies = static_cast<int16_t>(asset->strategyNames.size());
  table->numberOfInterrupts = static_cast<int16_t>(asset->interruptNames.size());
  table->numberOfHandlerMethods = static_cast<int16_t>(kInterruptHandlerMethodCount);
  for (int32_t t = 0; t < table->numberOfTables; ++t) {
    for (int32_t s = 0; s < table->numberOfStrategies; ++s) {
      interruptHandlerTableRow_s& row = table->tables[t][s];
      row.currentStrategy = static_cast<uint32_t>(s) + kInterruptFirstStrategyId;
      for (int32_t i = 0; i < table->numberOfInterrupts; ++i) {
        const tableInterruptMethodsDbDefinition_s& definition = asset->Definition(t, s, i);
        row.definitions[i].defaultNextStrategy = definition.defaultNextStrategy + kInterruptFirstStrategyId;
        row.definitions[i].handlerMethod = static_cast<int32_t>(definition.handlerMethod);
      }
    }
  }
  assetManCloseData(asset);
  *tablePtr = table;
}
DETIP_NATIVE(sub_825A8130, tableInterruptMethodsInit);

}  // namespace detip::native::table
