#pragma once

// app_ticker, native: the app's tick counter (Me_24) and the frame clock as the game's modules read them. The counter
// is stepped by appMainTickPreDraw (app_main_ida.cpp) once a frame; the frame clock is gl's ticker (the guest's block
// at 0x83D30240, game/gl/gl.h), measured from the platform's performance counter by glTickerTick at the start of the
// same frame. The original reads every one of these fields in place; the accessors are native only.

#include <cstdint>

#include "game/app/app_scene_types.h"

namespace detip::native::app {

// The tick counter (0x82C34528), made cleared on first use.
appTickerWorkspace_s* appTickerGetWorkspace();

// The counter's fields: the frames since boot (Me_24.ticks, read as the game's ticks and as its tick count), the
// frames since the last scene change (written by the scene kill), and the game seconds.
uint32_t appGetGameTicks();
uint32_t appGetTickCount();
uint32_t* appMainGetTicksSceneChange();
float appGetGameSeconds();

// The frame clock's fields: the frame's step in seconds (DeltaTick, +20 of the block at 0x83D30240: the real length
// clamped to five retraces, read as the delta tick and as the time scale), and the step of the frame before (+16),
// which the sound engine is given as the game's seconds (meAudioGameTimeCallback).
float appGetDeltaTick();
float appGetTimeScale();
float appGetAudioTimeScale();

}  // namespace detip::native::app

namespace detip::native::astar {

// Me_24.ticks as the path search history records it.
uint32_t GameTicks();

}  // namespace detip::native::astar

namespace detip::native::cutscene {

// DeltaTick as the perch state reads it.
float cutsceneGetDeltaTick();

}  // namespace detip::native::cutscene

namespace detip::native::entity {

// DeltaTick as the pincam's scene insert scales its tick by it.
float entityStrategyPincamGetDeltaTick();

}  // namespace detip::native::entity
