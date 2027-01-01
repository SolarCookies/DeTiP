// cutscene_events_loopsfx, native: the event that starts a looping sound on one of the cutscene's channels and stops
// it at the event's end (stage 1 game/cutscene/cutscene_events/cutscene_events_loopsfx.cpp).

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cutscene/cutscene.h"
#include "lib/fwaudio/audiosystemwrapper.h"

namespace detip::native::cutscene {

// cutsceneEventsLoopSfxExec(cutInst, node, events, avatar, startEndFlag): at its start, the event's sound on its
// channel of node, played flat, or at the tagged avatar when it has a tag (meBegin, inlined); at its end, that
// channel's sound stopped. The tag's object is taken without checking it was found.
void cutsceneEventsLoopSfxExec(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_LoopSfx_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  const uint32_t flag = static_cast<uint32_t>(startEndFlag);
  if (flag == static_cast<uint32_t>(kEventEnd)) {
    audio::audioCueStop(node->loopSfx[events->channel], 0);
    return;
  }
  if (flag != static_cast<uint32_t>(kEventStart)) {
    return;
  }
  const int32_t tag = events->tag;
  if (tag == -1) {
    // The original passes a third argument (0) the native audioMainPlayHash does not take.
    node->loopSfx[events->channel] = audio::audioMainPlayHash(&events->cue, events->volume);
    return;
  }
  ml::mlVec pos;
  const int8_t index = cutsceneInstGetIndex(cutInst, static_cast<uint32_t>(tag) & 0xFF);
  avatar::avatarPosGet(cutInst->objects[index].avInst, &pos);
  const float volume = events->volume;
  uint32_t cue = audio::audioPrepare3d(events->cue, &pos, 0);
  if (cue != 0) {
    audio::audioCueSetVolume(cue, volume);
    cue = audio::audioCuePlayPrepared(cue);
  }
  node->loopSfx[events->channel] = cue;
}
DETIP_NATIVE(sub_821F6180, cutsceneEventsLoopSfxExec);

}  // namespace detip::native::cutscene
