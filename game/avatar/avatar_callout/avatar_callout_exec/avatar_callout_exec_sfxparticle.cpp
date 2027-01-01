// avatar_callout_exec_sfxparticle, native: a sound and effect callout: the record's sound requested, its effect set up
// for the avatar.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_callout/avatar_callout_support.h"
#include "game/avatar/avatar_pending.h"

namespace detip::native::avatar {

// meExecSfx(record, runTime, inst, handle): the record's sound requested when it names a cue, then its effect set up
// when it has one; *handle (when given) is the effect's handle, -1 without an effect.
void meExecSfx(const db::dbCallout_CommonAndSize_s* record, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, uint32_t* handle) {
  const db::dbCalloutExtra_SfxParticle_s& sfx = db::dbCalloutRecord(record)->extra.sfxParticle;
  const char* cue = sfx.audioCue;
  if (cue[0] != 0) {
    avatarSfxRequestExecDefault(inst, static_cast<uint32_t>(sfx.avSfxChannel), cue, 0, 0, 0, 1.0f);
  }
  uint64_t fx;
  std::memcpy(&fx, sfx.aidOpCodeParticle, sizeof(fx));
  uint32_t result;
  if (fx == 0) {
    result = 0xFFFFFFFFu;
  } else {
    result = static_cast<uint32_t>(support::meSetupRunTimeForAvatar(inst, sfx.aidOpCodeParticle, runTime));
  }
  if (handle != nullptr) {
    *handle = result;
  }
}
DETIP_NATIVE(sub_821DFC38, meExecSfx);

}  // namespace detip::native::avatar
