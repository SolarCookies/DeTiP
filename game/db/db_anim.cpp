// db_anim, native: animation assets.

#include "game/db/db.h"

#include "core/native.h"
#include "lib/anim/anim.h"

namespace detip::native::db {

namespace {

constexpr const char* kNameAnim = "anim";  // 0x821165E4

}  // namespace

// dbAnimInitCallback(asset): an animation asset's init callback: true when animInitCallback succeeds (returns 0).
bool dbAnimInitCallback(void* asset) {
  return anim::animInitCallback(kNameAnim, static_cast<anim::animBase*>(asset)) == 0;
}
DETIP_NATIVE(sub_821FA0D0, dbAnimInitCallback);

}  // namespace detip::native::db
