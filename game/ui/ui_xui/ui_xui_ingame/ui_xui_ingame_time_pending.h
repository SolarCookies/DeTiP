#pragma once

// ui_xui_ingame_time, native: what the garden clock scene and the tag editor's list helpers call that has no native
// version yet. Declared only, with the guest symbol each stands for; the tag editor and the star menu share these.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::d3dx {

// D3DXQuaternionRotationYawPitchRoll(out, yaw, pitch, roll) (sub_82712728). (As in ui_xui_class_pinata_views_pending.h.)
ml::mlQuat* D3DXQuaternionRotationYawPitchRoll(ml::mlQuat* out, float yaw, float pitch, float roll);

}  // namespace detip::native::d3dx

namespace detip::native::pinata {

struct pinataClockState_s;  // the garden clock (stage 1 game/pinata)

// The clock state's +4: the seconds of the day. Read inline. (As in bif_pending.h.)
float pinataClockStateGetSecondsOfDay(const pinataClockState_s* state);

}  // namespace detip::native::pinata

namespace detip::native::player {

struct playerInst_s;

}  // namespace detip::native::player

namespace detip::native::support {

// supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) (sub_8258ABE8): a player's stat asked for. (As in
// support_pinata_msg_pending.h.)
uint32_t supportPinataMsg_Send_QueryPlayerStatForPlayer(uint32_t stat, player::playerInst_s* player);

}  // namespace detip::native::support

namespace detip::native::video {

// Whether the display is wide (the word at 0x83A561F0, Me.wideScreen). Read inline. (As in
// ui_xui_ingame_experiencebar_pending.h.)
int32_t videoMainIsWideScreen();

}  // namespace detip::native::video
