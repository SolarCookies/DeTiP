// app_ticker, native: the app's tick counter (Me_24) with the calls made after a number of ticks (stage 1
// game/app/app_ticker.cpp: their serialiser), and the frame clock's fields as the game's modules read them
// (app_ticker.h).

#include "game/app/app_ticker.h"

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/gl/gl.h"
#include "game/serialise/serialise.h"

namespace detip::native::app {

appTickerWorkspace_s* appTickerGetWorkspace() {
  static appTickerWorkspace_s* const workspace = NewArray<appTickerWorkspace_s>(1);
  return workspace;
}

uint32_t appGetGameTicks() {
  return appTickerGetWorkspace()->ticks;
}

uint32_t appGetTickCount() {
  return appTickerGetWorkspace()->ticks;
}

uint32_t* appMainGetTicksSceneChange() {
  return &appTickerGetWorkspace()->ticksSceneChange;
}

float appGetGameSeconds() {
  return appTickerGetWorkspace()->secs;
}

float appGetDeltaTick() {
  return gl::glTickerGetWorkspace()->secs;
}

float appGetTimeScale() {
  return gl::glTickerGetWorkspace()->secs;
}

float appGetAudioTimeScale() {
  return gl::glTickerGetWorkspace()->secsPrev;
}

// appTickerDelayed_Serialise(stream, delayed): the ticks left and the data pointer (the callback is not saved).
// Returns 1.
int32_t appTickerDelayed_Serialise(serialise::serialiseStream_s* stream, appTickerDelayed_s* delayed) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(appTickerDelayed_s)));
  RWInt(stream, &delayed->ticks, "ticks");
  RWPointer(stream, &delayed->data, "data");
  return 1;
}
DETIP_NATIVE(sub_821CB8F0, appTickerDelayed_Serialise);

}  // namespace detip::native::app

namespace detip::native::astar {

uint32_t GameTicks() {
  return app::appGetGameTicks();
}

}  // namespace detip::native::astar

namespace detip::native::cutscene {

float cutsceneGetDeltaTick() {
  return app::appGetDeltaTick();
}

}  // namespace detip::native::cutscene

namespace detip::native::entity {

float entityStrategyPincamGetDeltaTick() {
  return app::appGetDeltaTick();
}

}  // namespace detip::native::entity
