#pragma once

// cursor_marker_shop, native: what the marker's shop file calls that is not native yet. Each declaration names its stage
// 1 symbol and, where another pending header declared it first, repeats that signature word for word.

#include <cstdint>

#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

// avatarPosGet(avatar, pos) (rex_avatarPosGet_821EBC08): the avatar's world position. (As in avatar_pending.h.)
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos);

}  // namespace detip::native::avatar

namespace detip::native::app {

// glTickerWorkspace_s.secs (the float at 0x83D30254): the frame's length in seconds. Read inline. (As in
// cursor_cookiecutter_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. (As in
// cursor_camera_pending.h.)
uint32_t liveSessionInstIsClient(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::pinataobj {

// pinataobjGetLocName(tag) (sub_82523B38): the localised name of a pinata tag. (As in
// entity_avatar_pinata_crate_pending.h.)
const char16_t* pinataobjGetLocName(int32_t tag);

}  // namespace detip::native::pinataobj

namespace detip::native::traps {

// trapsManagerBaitTrap(trapAvatar, bait) (sub_825AB540): the trap baited. (As in entity_avatar_pinata_bag_pending.h.)
void trapsManagerBaitTrap(avatar::avatarInst_s* trapAvatar, avatar::avatarInst_s* bait);

// trapsManagerGetNumberOfTrapsThatCanBeCreated(sceneId) (sub_825ABF58). (As in
// entity_scenecontrol_pinata_slotmachine_pending.h.)
uint32_t trapsManagerGetNumberOfTrapsThatCanBeCreated(uint32_t sceneId);

// trapsManagerNetSendPlaceTraps() (sub_825A9F10) and trapsManagerNetSendBaitTraps() (sub_825AA438): the shop's basket
// of traps, or of bait, sent to the host.
void trapsManagerNetSendPlaceTraps();
void trapsManagerNetSendBaitTraps();

}  // namespace detip::native::traps
