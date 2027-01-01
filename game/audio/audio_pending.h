#pragma once

// audio_pending, native: what game/audio calls that has no native version yet. Each declaration names the guest
// function or data it stands for.

#include <cstdint>

#include "platform/platform_win32.h"

namespace detip::native::fwaudio {

struct audioInitData_s;

// audioInitData::audioInitData(self) (sub_82A4A690, stage 1 lib/fwaudio/audiosystem.cpp): the init data's defaults.
// fwaudio's own, not converted yet (docs/native_progress_fwaudio.md).
audioInitData_s* audioInitData__audioInitData(audioInitData_s* self);

}  // namespace detip::native::fwaudio

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string a label stands for, copied to aidText (128
// characters). (As in entity_scenecontrol_misc_pending.h.)
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

}  // namespace detip::native::game

namespace detip::native::gl {

// glMemPhysicalAllocNoWriteCombine(size, alignment) (sub_82222F88): physical memory, not write combined.
void* glMemPhysicalAllocNoWriteCombine(uint32_t size, uint32_t alignment);

}  // namespace detip::native::gl

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

// The audio's time scale: the float at +16 of the same block (0x83D30240), which the sound engine is given as the
// game's seconds.
float appGetAudioTimeScale();

// Me_24.ticks (the guest word at 0x82C34528): the game's tick count. (astar_pending.h has it as astar::GameTicks.)
uint32_t appGetGameTicks();

}  // namespace detip::native::app

