// avatar_callout_exec, native: one callout record carried out for an avatar, by its type: a sound, an effect at a
// locator, on a joint or in a volume, a rumble or a camera shake.

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_callout/avatar_callout_support.h"
#include "game/cam/cam.h"

namespace detip::native::avatar {

using namespace callout;

// avatarCalloutExecOnce(record, runTime, inst, other): the record carried out for the avatar by its type: a sound and
// effect, an emitter on a joint (its joint when attachToJoint is set, else -1), at a locator or in the volumes (all of
// them with useAllVolumes, else volMask), a rumble (for other instead when it is given) or a camera shake. The other
// types do nothing in retail.
void avatarCalloutExecOnce(const db::dbCallout_CommonAndSize_s* record, dbOpCodeRunTime_s* runTime, avatarInst_s* inst, avatarInst_s* other) {
  const db::dbCallout_s* callout = db::dbCalloutRecord(record);
  switch (record->calloutDb) {
    case db::kCalloutSfxParticle:
      meExecSfx(record, runTime, inst, nullptr);
      break;
    case db::kCalloutAttachedEmitter: {
      const db::dbCalloutExtra_AttachedEmitter_s& emitter = callout->extra.attachedEmitter;
      const int32_t joint = emitter.attachToJoint != 0 ? static_cast<int16_t>(emitter.jointRef) : -1;
      avatarEmitterInsertFromAidLocator(inst, emitter.emitterAid, joint, emitter.flags, runTime, emitter.scale);
      break;
    }
    case db::kCalloutAttachedEmitterLocator: {
      const db::dbCalloutExtra_AttachedEmitterLocator_s& emitter = callout->extra.attachedEmitterLocator;
      avatarCalloutExecAttachedEmitter(inst, emitter.emitterAid, static_cast<uint32_t>(emitter.locatorId) & 0xFFFFu, emitter.flags, runTime);
      break;
    }
    case db::kCalloutAttachedEmitterVolumes: {
      const db::dbCalloutExtra_AttachedEmitterVolumes_s& emitter = callout->extra.attachedEmitterVolumes;
      const uint32_t volumes = emitter.useAllVolumes != 0 ? 0xFFFFFFFFu : emitter.volMask;
      avatarEmitterInsertFromAidVolumes(inst, emitter.emitterAid, volumes, emitter.flags, runTime);
      break;
    }
    case db::kCalloutRumble:
      avatarCalloutExecRumble(record, runTime, other != nullptr ? other : inst);
      break;
    case db::kCalloutCamShake: {
      mlVec pos;
      if (!RunTimeWp(runTime, &pos)) {
        avatarPosGet(inst, &pos);
      }
      cam::camShakeExecAsset(inst->scene, callout->extra.camShake.camShakeAid, &pos);
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_821DFCD0, avatarCalloutExecOnce);

}  // namespace detip::native::avatar
