// avatar_callout_exec_rumble, native: a rumble callout: the pads rumble with the record's rumble asset, from where it
// plays.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_callout/avatar_callout_support.h"
#include "game/avatar/avatar_pending.h"

namespace detip::native::avatar {

using namespace callout;

namespace {

constexpr int32_t kAnyPad = -1;
constexpr int32_t kNoRumble = -2;  // a run time pad of -2 plays nothing

}  // namespace

// avatarCalloutExecRumble(record, runTime, inst): the record's rumble played at the run time's position or the
// avatar's, on the run time's pad (all pads without one) and scale (1 without one). It counts as local unless the
// avatar is owned by another box (objNetSyncProperties bit 2).
void avatarCalloutExecRumble(const db::dbCallout_CommonAndSize_s* record, const dbOpCodeRunTime_s* runTime, avatarInst_s* inst) {
  mlVec pos;
  if (!RunTimeWp(runTime, &pos)) {
    avatarPosGet(inst, &pos);
  }
  const int32_t pad = runTime != nullptr && (runTime->flags & kRunTimeHasPad) != 0 ? static_cast<int32_t>(runTime->pad) : kAnyPad;
  const float scale = runTime != nullptr && (runTime->flags & kRunTimeHasScale) != 0 ? runTime->scale : 1.0f;
  if (pad == kNoRumble) {
    return;
  }
  const uint32_t local = (~inst->objectInstance._netsync.properties >> 2) & 1u;
  pad::padHardwareRumbleExecAsset(db::dbCalloutRecord(record)->extra.rumble.rumbleAid, &pos, scale, pad, local, inst->scene);
}
DETIP_NATIVE(sub_821DFB38, avatarCalloutExecRumble);

}  // namespace detip::native::avatar
