// scene_timer, native: timers that count down in the scene's time, freeing a timer, the scene time's serialiser, and
// (placed after them by the linker) the scene transitions' fade starts and the fade to black's draw.

#include "game/scene/scene_control.h"

#include <bit>

#include "game/draw/draw.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control_pending.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float k255 = 255.0f;                                         // 0x82161110
constexpr float kFadeOutTime = std::bit_cast<float>(0x3C888889u);      // 0x82161294, a sixtieth of a second
constexpr float kFadeInTime = 0.5f;                                    // 0x820CC70C

// The depth mode the fade to black draws with: compare without writing.
constexpr uint32_t kZModeTestOnly = 2;

// The byte of the fade colour that is its alpha.
constexpr uint32_t kFadeAlpha = 3;

// A sub structure of the clock (gameStats, timeStep): a begin, its fields, and an end whose result is not checked; a
// failed begin fails it.
template <typename T, typename Body>
void SubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, serialise::kNodeSubStructure, 0) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(T));
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, sizeof(T));
}

// A transition moved to state over seconds: sceneTransitionSetMode as the fade starts inline it (the mode is never idle
// here), then the fade's time and length.
void StartFade(sceneTransition_s* transition, int32_t state, float seconds) {
  sceneTransitionSetMode(transition, state);
  transition->time = seconds;
  transition->duration = seconds;
}

}  // namespace

// sceneTimerFree(timer): everyone in the timer's scene told it goes, the timer unlinked from its avatar's and its
// scene's lists and freed; its avatar's timer bit cleared when it holds no other (name proposed; neighbour placed).
void sceneTimerFree(sceneTimer_s* timer) {
  app::appScene_s* const scene = avatar::avatarInstGetScene(timer->avatar);
  sceneMsgTimer_s msg;
  obj::objMsgInit(&msg.header, kMsgSceneTargetRemoved);
  msg.timer = timer;
  msg.unknown_08 = 0;
  sceneObjMsgSendToAllInScene(scene, &msg.header);
  SceneListUnlink(&timer->avatarListNode);
  SceneListUnlink(&timer->sceneListNode);
  avatar::avatarInst_s* const avatar = timer->avatar;
  if (avatar::avatarInstGetTargetSentinel(avatar)->nextPtr == nullptr) {
    scenePartitionInst_s* const partition = avatar::avatarInstGetPartitionInst(avatar);
    partition->listMask &= ~kAvatarListHasTimer;
  }
  gl::glMemFree(timer);
}
DETIP_NATIVE(sub_8226EE40, sceneTimerFree);

// sceneTimerCountDown(time, timer): *timer counted down by the scene's time step (none while time stands still); 1 when
// it runs out now, leaving it at 0.
int32_t sceneTimerCountDown(sceneTime_s* time, float* timer) {
  float step = 0.0f;
  if (!(time->pauseTimer > 0.0f)) {
    step = time->scale * app::appGetDeltaTick();
  }
  const float left = *timer;
  if (!(left > 0.0f)) {
    return 0;
  }
  const float now = left - step;
  *timer = now;
  if (now > 0.0f) {
    return 0;
  }
  *timer = 0.0f;
  return 1;
}
DETIP_NATIVE(sub_8226EF18, sceneTimerCountDown);

// The clock's time scale, read inline by the original.
float sceneTimeGetScale(const sceneTime_s* time) {
  return time->scale;
}

// The clock's pause timer (above 0 while the scene's time stands still), read inline by the original.
float sceneTimeGetPause(const sceneTime_s* time) {
  return time->pauseTimer;
}

// sceneTransitionFadeToBlackDraw(transition): while fading in, the fade's alpha from 255 at the start down to 0 over
// its length, and the draw state reset for the fade (depth tested, not written).
void sceneTransitionFadeToBlackDraw(sceneTransition_s* transition) {
  if (transition->mode != kSceneTransitionFadeIn) {
    return;
  }
  const float alpha = ml::mlMap(transition->time, transition->duration, 0.0f, k255, 0.0f);
  render::drawCommonGetFadeColour()[kFadeAlpha] = static_cast<uint8_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<double>(alpha)));
  render::drawCommonResetStateNoBlock(render::renderGetDevice());
  render::drawCommonSetZMode(render::renderGetDevice(), kZModeTestOnly);
}
DETIP_NATIVE(sub_8226F3C8, sceneTransitionFadeToBlackDraw);

// sceneTransitionFadeToBlackStartFadeOut(transition): its word at +0x1138 cleared.
void sceneTransitionFadeToBlackStartFadeOut(sceneTransition_s* transition) {
  transition->unknown_1138 = 0;
}
DETIP_NATIVE(sub_8226F448, sceneTransitionFadeToBlackStartFadeOut);

// sceneTransitionNoneStartFadeOut(transition): the transition fading out, over a sixtieth of a second.
void sceneTransitionNoneStartFadeOut(sceneTransition_s* transition) {
  StartFade(transition, kSceneTransitionFadeOut, kFadeOutTime);
}
DETIP_NATIVE(sub_8226F458, sceneTransitionNoneStartFadeOut);

// sceneTransitionNoneStartFadeIn(transition): the transition fading in, over half a second.
void sceneTransitionNoneStartFadeIn(sceneTransition_s* transition) {
  StartFade(transition, kSceneTransitionFadeIn, kFadeInTime);
}
DETIP_NATIVE(sub_8226F4F0, sceneTransitionNoneStartFadeIn);

// sceneTimerWorkspace_Serialise(stream, toBeSerialised): the scene's clock: scale (a read scale of 0 becomes 1),
// elapsedTotalSecs, elapsedSecs, gameStats (timer, tickedOn), elapsedTicks, pauseTimer, timeStep (count, remainder).
// The two sub structures are cleared when their begin fails on a read; their ends are not checked. Always 1.
int32_t sceneTimerWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneTimerWorkspace_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneTimerWorkspace_s));
  RWFloat(stream, &toBeSerialised->scale, "scale");
  if (stream->streamType == kStreamRead && toBeSerialised->scale == 0.0f) {
    toBeSerialised->scale = 1.0f;
  }
  RWFloat(stream, &toBeSerialised->elapsedTotalSecs, "elapsedTotalSecs");
  RWFloat(stream, &toBeSerialised->elapsedSecs, "elapsedSecs");
  sceneTimerGameStats_s* const gameStats = &toBeSerialised->gameStats;
  SubStructure(stream, gameStats, "gameStats", [&] {
    RWFloat(stream, &gameStats->timer, "timer");
    RWInt(stream, &gameStats->tickedOn, "tickedOn");
  });
  RWInt(stream, &toBeSerialised->elapsedTicks, "elapsedTicks");
  RWFloat(stream, &toBeSerialised->pauseTimer, "pauseTimer");
  glTickerTimeStep_s* const timeStep = &toBeSerialised->timeStep;
  SubStructure(stream, timeStep, "timeStep", [&] {
    RWInt(stream, &timeStep->count, "count");
    RWFloat(stream, &timeStep->remainder, "remainder");
  });
  return 1;
}
DETIP_NATIVE(sub_8226EF78, sceneTimerWorkspace_Serialise);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's clock (+0xC20).
scene::sceneTime_s* appSceneGetTime(appScene_s* scene) {
  return &scene->timer;
}

}  // namespace detip::native::app
