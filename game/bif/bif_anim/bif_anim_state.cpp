// bif_anim_state, native: an anim's state saved and restored (for the net sync of a part and for its own restore).

#include <cstdint>

#include "game/asset/asset.h"
#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "lib/anim/anim.h"
#include "core/native.h"

namespace detip::native::bif {

namespace {

// The flower plants whose head is told when a forced state reverses their growth (the owner's pinata tag).
constexpr int32_t kTagFlowerA = 1089;
constexpr int32_t kTagFlowerB = 1090;

}  // namespace

// bifAnimStateDump(anim, state, force): the anim's ids, whether it plays and is paused (both set when forced), its
// position and speed in its cycle (0 and 1 when it does not play).
void bifAnimStateDump(bifAnim_s* anim, bifAnimState_s* state, uint32_t force) {
  if (force != 0) {
    state->paused = 1;
    state->started = 1;
  } else {
    state->started = bifAnimIsStarted(anim);
    state->paused = bifAnimIsPaused(anim);
  }
  state->forced = force;
  state->useRandomVariation = anim->useRandomVariation;
  CopyAid(state->animationAid, anim->animationAid);
  CopyAid(state->animationEventAid, anim->animationEventAid);
  if (state->started == 0) {
    state->unknown_28 = 0;
    state->position = 0.0f;
    state->speedAsDuration = 1.0f;
    return;
  }
  const anim::animCtrl_s* stream = AnimStream(anim);
  float position = 0.0f;
  if (stream != nullptr) {
    position = anim::animGetPosition(&stream->state.header);
  }
  state->position = position;
  stream = AnimStream(anim);
  float speed = 0.0f;
  if (stream != nullptr) {
    speed = anim::animGetSpeedAsDuration(&stream->state.header);
  }
  state->speedAsDuration = speed;
  state->unknown_28 = 0;
}
DETIP_NATIVE(sub_822B0D60, bifAnimStateDump);

// bifAnimStateRestore(anim, state, owner, keepRunning, setAids): the anim brought to a dumped state. A forced state
// restarts the anim at the end of its cycle, paused once more (keepRunning stops a playing one, leaves a stopped one);
// otherwise the anim is started when it is not, put at the dumped position and speed, and paused or unpaused to match.
// A flower owner with a forced state has its head told first.
void bifAnimStateRestore(bifAnim_s* anim, const bifAnimState_s* state, avatar::avatarInst_s* owner, uint32_t keepRunning, uint32_t setAids) {
  anim->useRandomVariation = state->useRandomVariation;
  const int32_t tag = avatar::avatarInstGetOwnJuice(owner)->tag;
  if ((tag == kTagFlowerA || tag == kTagFlowerB) && state->forced != 0) {
    support::supportPinataMsg_Send_ReversingGrowth(reinterpret_cast<obj::objInst_s*>(entity::BifPlantOf(owner)->collaboration.get()));
  }
  if (state->started != 0 && setAids != 0) {
    bifAnimSetAnimAid(anim, state->animationAid, state->animationEventAid);
  }
  // Natively an anim the game does not have is not started either (a crate a photo brought may ask for any).
  if (state->started == 0 || asset::assetDbExists(anim->animationAid) == 0) {
    if (bifAnimIsStarted(anim) != 0) {
      bifAnimStop(anim);
    }
    return;
  }
  if (state->forced != 0) {
    if (bifAnimIsStarted(anim) != 0) {
      if (keepRunning != 0) {
        bifAnimStop(anim);
        return;
      }
    } else {
      if (keepRunning != 0) {
        return;
      }
      bifAnimStart(anim);
    }
    avatar::animMixerSetStreamCycle(anim->mixer, anim->animStreamId, 1.0f);
    PauseAnimStream(anim);
    return;
  }
  if (bifAnimIsStarted(anim) == 0) {
    bifAnimStart(anim);
  }
  // The original measures the stream's length here and drops it.
  const anim::animCtrl_s* stream = AnimStream(anim);
  if (stream != nullptr) {
    anim::animGetLength(&stream->state.header);
  }
  avatar::animMixerSetStreamCycleTime(anim->mixer, anim->animStreamId, state->speedAsDuration);
  avatar::animMixerSetStreamCycle(anim->mixer, anim->animStreamId, state->position);
  if (state->paused != 0) {
    if (bifAnimIsPaused(anim) == 0) {
      PauseAnimStream(anim);
    }
    return;
  }
  if (bifAnimIsPaused(anim) != 0) {
    bifAnimUnPause(anim);
  }
}
DETIP_NATIVE(sub_822B0F28, bifAnimStateRestore);

}  // namespace detip::native::bif
