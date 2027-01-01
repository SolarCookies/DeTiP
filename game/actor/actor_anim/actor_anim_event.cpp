// actor_anim_event, native: the anim events every actor answers (before its body does): a stream's cycle fading out,
// and the juice colour's alpha blended along the event's time.

#include <algorithm>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "core/native.h"

namespace detip::native::actor {

namespace {

constexpr uint16_t kEventStreamFade = 5;
constexpr uint16_t kEventBlend = 78;

// The last phase a blend answers in (phases below it).
constexpr uint32_t kBlendPhases = 3;

// A mixer stream's fade: out, and freed at 0.
constexpr int32_t kFadeOutAndFree = 3;

// The alpha of the actor's juice colour (its team data, guest +120, the alpha at +0x1E4) lowered to value (only ever
// lowered); nothing without a juice.
void LowerAlpha(avatar::avatarInst_s* avatar, float value) {
  auto* const juice = static_cast<pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (juice != nullptr && value < juice->colour.alpha) {
    juice->colour.alpha = value;
  }
}

}  // namespace

// actorAnimEventHandler(avatar, msg): a stream fade (event 5) sets the message's stream to fade out over the rest of
// its cycle; a blend (event 78, for phases below 3) lowers the juice colour's alpha to the event's value at the
// message's time: the start value before the start time, the end value after the end time, the linear blend between.
// Always 0.
uint32_t actorAnimEventHandler(avatar::avatarInst_s* avatar, obj::objMsg_s* msg) {
  const actorAnimEventMsg_s* event = AsMsg<actorAnimEventMsg_s>(msg);
  const actorAnimEventHead_s* info = reinterpret_cast<const actorAnimEventHead_s*>(event->event.get());
  const uint16_t type = info->common.eventId;
  if (type == kEventStreamFade) {
    const uint32_t stream = event->stream;
    const float cycleTime = avatar::avatarAnimGetStreamCycleTime(avatar, stream);
    anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(avatar);
    if (mixer == nullptr || stream == 0) {
      return 0;
    }
    anim::animMixerStreamUnit_s* entry = &mixer->streamUnits[stream];
    if (entry->anCtrl != nullptr) {
      const float time = event->cycle;
      entry->fadeDir = kFadeOutAndFree;
      entry->fadeTime = (1.0f - time) * cycleTime;
    }
    mixer->dirty = 1;
    return 0;
  }
  if (type != kEventBlend || event->phase >= kBlendPhases) {
    return 0;
  }
  const actorAnimEventBlend_s* blend = reinterpret_cast<const actorAnimEventBlend_s*>(info);
  const float time = event->cycle;
  const float start = blend->extra.fadeStart;
  if (time < start) {
    LowerAlpha(avatar, blend->extra.baseAlpha);
    return 0;
  }
  const float end = blend->extra.fadeEnd;
  if (time > end) {
    LowerAlpha(avatar, blend->extra.targetAlpha);
    return 0;
  }
  float phase;
  if (end == start) {
    phase = 1.0f;
  } else {
    const float fraction = (time - start) / (end - start);
    phase = fraction > 1.0f ? 1.0f : std::max(0.0f, fraction);
  }
  const float from = blend->extra.baseAlpha;
  LowerAlpha(avatar, from + (blend->extra.targetAlpha - from) * phase);
  return 0;
}
DETIP_NATIVE(sub_821A01E8, actorAnimEventHandler);

}  // namespace detip::native::actor
