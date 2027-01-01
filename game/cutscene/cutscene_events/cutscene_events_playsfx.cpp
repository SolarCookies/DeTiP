// cutscene_events_playsfx, native: the events that play one shot sounds (stage 1
// game/cutscene/cutscene_events/cutscene_events_playsfx.cpp): one with no position, several channels at once, placed at
// an avatar, and the footstep that matches the ground under the camera.

#include <cstdint>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_pos_ida.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/cutscene/cutscene.h"
#include "game/cutscene/cutscene_pending.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_types.h"
#include "game/support/support_core.h"

namespace detip::native::cutscene {

namespace {

// PlaySfxMultiChannel's cues.
constexpr uint32_t kChannels = 5;

// The foot names (0x82BF750C): the table holds one name; the original reads a higher foot past it into the event
// size table that follows, so natively every foot is the first. The footstep prefix (0x820A0E08) is empty.
constexpr const char* kFootNames[] = {"BOY"};
constexpr const char* kFootStepPrefix = "";

// The bytes of a footstep's cue name.
constexpr uint32_t kCueNameSize = 128;

}  // namespace

// cutsceneEventsPlaySfx(cutInst, node, events, avatar, startEndFlag): the event's sound played once with no position at
// its volume, when it has a cue (events 1 and 30). The startEndFlag is not read.
void cutsceneEventsPlaySfx(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfx_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  app::appScene_s* const scene = cutInst->ws->scene;
  if (events == nullptr || events->cue == 0) {
    return;
  }
  scene::sceneSfxOneShotHash(scene, &events->cue, nullptr, nullptr, events->volume);
}
DETIP_NATIVE(sub_821F6390, cutsceneEventsPlaySfx);

// cutsceneEventsPlaySfxMultiChannel(cutInst, node, events, avatar, startEndFlag): at its start, the event's cues that
// are set gathered into a list on the stack, which nothing plays any more (the retail build lost the call).
void cutsceneEventsPlaySfxMultiChannel(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfxMultiChannel_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (startEndFlag != kEventStart) {
    return;
  }
  uint64_t cues[kChannels] = {};
  uint32_t count = 0;
  for (uint32_t i = 0; i < kChannels; ++i) {
    if (events->cues[i] != 0) {
      cues[count] = events->cues[i];
      ++count;
    }
  }
}
DETIP_NATIVE(sub_821F6270, cutsceneEventsPlaySfxMultiChannel);

// cutsceneEventsPlaySfx3D(cutInst, node, events, avatar, startEndFlag): the event's sound played once at the tagged
// avatar, when it has a tag and a cue. The startEndFlag is not read, and the tag's object is not checked.
void cutsceneEventsPlaySfx3D(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfx3D_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  const int32_t tag = events->tag;
  if (tag == -1) {
    return;
  }
  ml::mlVec pos;
  const int8_t index = cutsceneInstGetIndex(cutInst, static_cast<uint32_t>(tag) & 0xFF);
  avatar::avatarPosGet(cutInst->objects[index].avInst, &pos);
  const float volume = events->volume;
  app::appScene_s* const scene = cutInst->ws->scene;
  if (events->cue == 0) {
    return;
  }
  scene::sceneSfxOneShotHash(scene, &events->cue, &pos, nullptr, volume);
}
DETIP_NATIVE(sub_821F6308, cutsceneEventsPlaySfx3D);

// cutsceneEventsPlaySfxFootDown(cutInst, node, events, avatar, startEndFlag): a footstep for the event's foot that
// matches the ground under the main camera (the origin without one), when there is ground and a matching sound.
void cutsceneEventsPlaySfxFootDown(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_PlaySfxFootDown_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  ml::mlVec pos;
  app::appScene_s* const scene = cutInst->ws->scene;
  const cam::camVirt_s* const camera = cam::camMainGetWorkspace()->virtCam;
  float x;
  if (camera != nullptr) {
    x = camera->pos.x;
    pos.y = camera->pos.y;
    pos.z = camera->pos.z;
  } else {
    x = 0.0f;
    pos.z = 0.0f;
    pos.y = 0.0f;
  }
  pos.x = x;
  const uint8_t surface = scene::sceneAStarGetSurfaceTypeAtPosition(&scene->aStar, &pos);
  if (surface == 0) {
    return;
  }
  char cue[kCueNameSize] = {};
  support::supportFootStepGetBestMatch(cue, kFootNames[0], kFootStepPrefix, surface);
  if (cue[0] == 0) {
    return;
  }
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_821F63D0, cutsceneEventsPlaySfxFootDown);

// cutsceneEventsStreamOneShotSet(cutInst, node, events) (name proposed; event 10): the event's cue becomes the
// cutscene's one shot stream, which a flush stops. No retail cutscene has the event.
void cutsceneEventsStreamOneShotSet(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_StreamOneShot_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  node->streamOneShot = events->cue;
}
DETIP_NATIVE(sub_821F5020, cutsceneEventsStreamOneShotSet);

// cutsceneEventsStreamOneShotClear(cutInst, node, events) (name proposed; event 11): the one shot stream forgotten when
// it is the event's cue. No retail cutscene has the event.
void cutsceneEventsStreamOneShotClear(cutsceneStackNode_s* cutInst, cutsceneEventsNode_s* node, cutsceneEvent_StreamOneShot_Structure_s* events, avatar::avatarInst_s* avatar, int32_t startEndFlag) {
  if (events->cue == node->streamOneShot) {
    node->streamOneShot = 0;
  }
}
DETIP_NATIVE(sub_821F5098, cutsceneEventsStreamOneShotClear);

}  // namespace detip::native::cutscene
