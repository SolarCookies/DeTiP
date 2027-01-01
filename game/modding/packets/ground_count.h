#pragma once

// ground count, native only: how much of a garden's ground is a mod's packet's (docs/native_fabric_packets.md 5). To the
// game a packet's ground is its base's, and is in its base's count of the tags, the coverage and all that asks for them.
// These counts are beside those: the same vertices, by whose they are.
//
// Game thread.

#include <cstdint>
#include <vector>

#include "game/modding/packets/ground_layer.h"
#include "game/modding/packets/packets.h"

namespace detip::native::modding::packets {

struct GroundCount {
  const Packet* packet = nullptr;
  uint32_t vertices = 0;
  float share = 0.0f;  // of the whole grid, as diggablesurfaceInstGetCoverageStats gives the bases'
};

// Every packet of a mod that is the ground's topmost somewhere, in the order of Packets(). Looks at every vertex, but only
// of a ground a mod's packet was poured on.
std::vector<GroundCount> CountGround(const Ground* ground);

}  // namespace detip::native::modding::packets
