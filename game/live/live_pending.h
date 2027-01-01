#pragma once

// live, native: what the live code calls in other modules that has no native version yet, and the live functions
// stage 1 never decompiled. Declared only, with the guest symbol each stands for; where another pending header already
// declares one, the declaration here is the same. The online services are in live_online_pending.h.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/game/game.h"
#include "game/game_live/game_live.h"
#include "game/obj/obj_id.h"

namespace detip::native::anim {

struct animMixerStreamUnit_s;

// animMixerGetStreamAnimationName(stream) (sub_821C2DC0): the name of a stream's animation. (As in avatar_pending.h.)
const char* animMixerGetStreamAnimationName(const animMixerStreamUnit_s* stream);

}  // namespace detip::native::anim

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app


namespace detip::native::ui {

// The signed in user of MeUiSystemInst (0x83DBD4C0 +0x2C). (As in cursor_cookiecutter_pending.h.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::libcmt {

// sprintf_s, strncpy_s and wcsncpy_s (the guest CRT's). (As in app_pending.h.)
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi
