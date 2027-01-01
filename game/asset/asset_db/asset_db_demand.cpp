// asset_db_demand, native: the demand database: assets loaded on demand when a callback names their file (the texts,
// loctext). The guest loaded the named file as a section; natively the assets layer opens the installed asset.

#include <cstdlib>

#include "core/native.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::asset {

namespace {

constexpr int32_t kDemandSpeed = 2;

// Every asset the demand database has carries this timestamp.
constexpr uint32_t kDemandTimeStamp = 2;

assetDbDemand_s* DemandDb(uint32_t dbId) {
  return static_cast<assetDbDemand_s*>(static_cast<void*>(GetDb(dbId)->userData));
}

// The free and find callbacks the guest gives the demand database: nullsub_1 (0x8249E9D0) and a shared function that
// does nothing (0x825CE718).
void DemandFree(uint32_t dbId, const uint8_t* aid, void* virtualData) {
}

int32_t DemandFind(uint32_t dbId, const uint8_t* aid, char* name) {
  return 0;
}

}  // namespace

// meAssetDbDemandAdd(): registers the demand database over the texts. Retail inlines assetDbInsertX, without the list
// callbacks; it writes the slot at address 0 when all four are taken, which natively stops the program.
void meAssetDbDemandAdd() {
  assetDbDemand_s* demand = static_cast<assetDbDemand_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(assetDbDemand_s))));
  demand->getFileNameFunc = nullptr;
  assetDb_s* db = nullptr;
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    if (DbSlot(i)->id == 0) {
      db = DbSlot(i);
      break;
    }
  }
  if (db == nullptr) {
    std::abort();
  }
  const uint32_t counted = assetDbGetNextId() + 1;
  assetDbGetNextId() = counted;
  db->id = counted == 0 ? 1 : counted;
  db->loadAsyncFunc = nullptr;
  db->openFunc = nullptr;
  db->listFunc = nullptr;
  db->listByHashFunc = nullptr;
  db->userData = demand;
  db->getTimeStampFunc = meDemandGetTimeStamp;
  db->loadFunc = meDemandLoad;
  db->findFunc = DemandFind;
  db->freeFunc = DemandFree;
  db->speed = kDemandSpeed;
  demand->getFileNameFunc = meGetLoctextFilename;
}
DETIP_NATIVE(sub_821CD198, meAssetDbDemandAdd);

// meDemandGetTimeStamp(dbId, aid, userIndex): 2 when the callback names a file for aid, else 0.
uint32_t meDemandGetTimeStamp(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex) {
  const char* filename = DemandDb(dbId)->getFileNameFunc(dbId, aid);
  return filename != nullptr ? kDemandTimeStamp : 0;
}
DETIP_NATIVE(sub_821CD290, meDemandGetTimeStamp);

// meDemandLoad(dbId, aid, userIndex, virtualData, virtualSize, physicalSize, section, extra): the asset the callback
// names, opened. Returns 1, or 0 after reporting a dirty disc. The guest also cleared an 80 byte local it never used.
int32_t meDemandLoad(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra) {
  DemandDb(dbId)->getFileNameFunc(dbId, aid);
  *extra = 0;
  int32_t error = 0;
  uint32_t size = 0;
  Ptr<void> data = nullptr;
  uint32_t physical = 0;
  *section = assetSectionLoadFromDisk(aid, &data, &size, &physical, &error, 0);
  if (error != 0) {
    app::appErrorReportDirtyDisk(error);
    return 0;
  }
  *virtualData = data;
  *virtualSize = size;
  *physicalSize = physical;
  return 1;
}
DETIP_NATIVE(sub_821CD2D8, meDemandLoad);

}  // namespace detip::native::asset
