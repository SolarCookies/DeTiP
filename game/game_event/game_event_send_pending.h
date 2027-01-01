#pragma once

// game_event_send, native: what the game event senders call that has no native version yet. Declared only, with the
// guest symbol each stands for.

#include <cstdint>

namespace detip::native::net {
struct netPackInst_s;
}  // namespace detip::native::net

namespace detip::native::live {

struct liveMsg_s;

// The live messages' header pack (g_liveMsgsInstNetpack, 0x83D3C9B8) and whether the session of a key is hosted here
// (liveSessionInstIsHosting, sub_821C2158; 1 without a running session). Defined in live (live.h, which does not
// compile beside the pinata actor's and the ui game's pending headers).
net::netPackInst_s* liveMsgsGetPack();
uint32_t liveSessionInstIsHosting(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::generator2 {

// generator2GeneratorHandleRemoteSighting(msg, size) (sub_824EDE38): a pinata sighting from another machine (event
// message 398). Stays in stage 1 for now (generator2.h).
uint32_t generator2GeneratorHandleRemoteSighting(live::liveMsg_s* msg, uint32_t size);

}  // namespace detip::native::generator2

namespace detip::native::stats {

struct statsActorCommon_s;

}  // namespace detip::native::stats
