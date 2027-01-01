// net_sync_bif_anim, native: an anim's create pack, the live version, and the pack every version's goes through (stage
// 1 net_sync_support.h's BifAnimPackCreate, inlined): the anim's stream index, position, speed as a duration, whether
// it started and is paused (both forced on for a complete anim), whether it is complete, and its random variation
// flag; the live version also sends its cycle duration scale.

#include "core/native.h"
#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "lib/anim/anim.h"

namespace detip::native::net {

namespace {

}  // namespace

// An anim that has not started sends index 0, position 0 and duration 1. Each of position and duration is 0 when the
// anim's stream plays nothing.
void BifAnimPackCreate(const netPackInst_s* pack, bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete, bool withExtra) {
  uint32_t index = 0;
  float position = 0.0f;
  float duration = 0.0f;
  uint32_t started = 0;
  uint32_t paused = 0;
  uint32_t isStarted = 1;
  if (isAnimComplete != 0) {
    started = 1u;
    paused = 1u;
  } else {
    isStarted = bif::bifAnimIsStarted(anim) != 0 ? 1u : 0u;
    started = isStarted;
    paused = bif::bifAnimIsPaused(anim) != 0 ? 1u : 0u;
  }
  const uint32_t complete = isAnimComplete != 0 ? 1u : 0u;
  const uint32_t flag = anim->useRandomVariation != 0 ? 1u : 0u;
  if (isStarted != 0) {
    index = anim->animStreamId;
    const anim::animCtrl_s* stream = bif::AnimStream(anim);
    position = stream != nullptr ? anim::animGetPosition(&stream->state.header) : 0.0f;
    stream = bif::AnimStream(anim);
    duration = stream != nullptr ? anim::animGetSpeedAsDuration(&stream->state.header) : 0.0f;
  } else {
    index = 0u;
    position = 0.0f;
    duration = 1.0f;
  }
  netPackInstCompressTo(pack, buffer, &index, 0u, *offset);
  netPackInstCompressTo(pack, buffer, &position, 1u, *offset);
  netPackInstCompressTo(pack, buffer, &duration, 2u, *offset);
  netPackInstCompressTo(pack, buffer, &started, 3u, *offset);
  netPackInstCompressTo(pack, buffer, &paused, 4u, *offset);
  netPackInstCompressTo(pack, buffer, &complete, 5u, *offset);
  netPackInstCompressTo(pack, buffer, &flag, 6u, *offset);
  if (withExtra) {
    netPackInstCompressTo(pack, buffer, &anim->animCycleDurationScale, 7u, *offset);
  }
  *offset += pack->sizeInBits;
}

// _netSyncBifAnimUnpackCreate and its copies: the anim fields read into the anim state: the stream index into its
// unknown_28, then position, duration, started, paused, complete (as forced) and the flag (as useRandomVariation), and
// the live version's cycle duration scale.
void BifAnimUnpackCreate(const netPackInst_s* pack, bif::bifAnimState_s* state, float* extra, const uint8_t* buffer, uint32_t* offset) {
  netPackInstCompressFrom(pack, buffer, &state->unknown_28, 0u, *offset);
  netPackInstCompressFrom(pack, buffer, &state->position, 1u, *offset);
  netPackInstCompressFrom(pack, buffer, &state->speedAsDuration, 2u, *offset);
  netPackInstCompressFrom(pack, buffer, &state->started, 3u, *offset);
  netPackInstCompressFrom(pack, buffer, &state->paused, 4u, *offset);
  netPackInstCompressFrom(pack, buffer, &state->forced, 5u, *offset);
  netPackInstCompressFrom(pack, buffer, &state->useRandomVariation, 6u, *offset);
  if (extra != nullptr) {
    netPackInstCompressFrom(pack, buffer, extra, 7u, *offset);
  }
  *offset += pack->sizeInBits;
}

// _netSyncBifAnimPackCreate(anim, buffer, offset, isAnimComplete): the live anim pack, with the cycle duration scale.
void _netSyncBifAnimPackCreate(bif::bifAnim_s* anim, uint8_t* buffer, uint32_t* offset, int32_t isAnimComplete) {
  BifAnimPackCreate(&netSyncBifGetWorkspace()->anim, anim, buffer, offset, isAnimComplete, true);
}
DETIP_NATIVE(sub_824FA420, _netSyncBifAnimPackCreate);

// _netSyncBifAnimUnpackCreate(params, buffer, offset): the live anim pack read into the anim create params.
void _netSyncBifAnimUnpackCreate(netSyncBifAnimCreateParams_s* params, const uint8_t* buffer, uint32_t* offset) {
  BifAnimUnpackCreate(&netSyncBifGetWorkspace()->anim, &params->state, &params->cycleDurationScale, buffer, offset);
}
DETIP_NATIVE(sub_824FA640, _netSyncBifAnimUnpackCreate);

}  // namespace detip::native::net
