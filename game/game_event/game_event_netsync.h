#pragma once

// game_event net sync, native: game events sent to the other machines of the session and handled when they arrive
// (stage 1 game/game_event/game_event_netsync.cpp).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::platform::online {

struct liveMsg_s;

}  // namespace detip::native::platform::online

namespace detip::native::game_event {

void gameEventNetSyncSendCharacterEvent(uint32_t key, uint32_t character, uint32_t line, avatar::avatarInst_s* avatarA, avatar::avatarInst_s* avatarB, avatar::avatarInst_s* avatarC);
void gameEventNetSyncSendNewResident(uint32_t unused, avatar::avatarInst_s* avatar);
void gameEventNetSync_meHandleNewResident(const platform::online::liveMsg_s* msg, uint32_t size);
uint32_t meHandleCharacterEvent(const platform::online::liveMsg_s* msg, uint32_t size);

}  // namespace detip::native::game_event
