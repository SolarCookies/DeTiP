// db_id, native: the chains of typed records asset data is made of, each record's size by its type.

#include "game/db/db.h"

#include "core/native.h"
#include "game/db/db_pending.h"

namespace detip::native::db {

namespace {

constexpr int32_t kRecordNull = 0;  // dbID_Null, the end of a chain

// The size of each record type (g_dbIdRecordSizes, 0x82116600): Null, RegionId, PinataEntry, PinataPeekWalkthrough and
// PinataReturn. No native asset is a chain any more (the installer converts entry points to json), so a chain keeps
// the retail layout.
constexpr uint32_t kRecordSizes[] = {4, 8, 20, 12, 8};

// dbIdGetNext, inlined: the record after this one, by its type's size.
dbIdCommon_s* NextRecord(dbIdCommon_s* record, int32_t type) {
  return reinterpret_cast<dbIdCommon_s*>(reinterpret_cast<uint8_t*>(record) + kRecordSizes[type]);
}

}  // namespace

// dbIdGetNextOfType(common, enumId): the first record after common of type enumId, or null at the end of the chain.
dbIdCommon_s* dbIdGetNextOfType(dbIdCommon_s* common, int32_t enumId) {
  int32_t type = common->type;
  if (type == kRecordNull) {
    return nullptr;
  }
  dbIdCommon_s* record = common;
  for (;;) {
    record = NextRecord(record, type);
    type = record->type;
    if (type == enumId) {
      return record;
    }
    if (type == kRecordNull) {
      return nullptr;
    }
  }
}
DETIP_NATIVE(sub_821FAF80, dbIdGetNextOfType);

}  // namespace detip::native::db
