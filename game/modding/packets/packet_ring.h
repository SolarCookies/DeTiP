#pragma once

// packet ring, native only: which mod's packet is on which leaf of the star menu's packet ring
// (docs/native_fabric_packets.md 7). The first page is the game's own ring with the player's packets on the leaves the
// game leaves empty, so the game's four stay where they are; the packets that do not fit there have pages of their own.
// With more than one page the last leaf of each opens the next, and the last page's the first.

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "game/modding/packets/packets.h"

namespace detip::native::modding::packets {

inline constexpr uint32_t kRingLeaves = 8;

struct RingPage {
  bool showsGames = false;                           // the first page: the game's own ring under the mods' packets
  std::array<const Packet*, kRingLeaves> packets{};  // null for a leaf without a mod's packet
  std::optional<uint32_t> moreLeaf;                  // the one that opens the next page
};

// A page of the ring (counted from 0, and past the last from 0 again), the player's packets in their order. `taken` says
// which leaves the game's own ring has something on.
RingPage LayOutRing(std::span<const Packet* const> owned, const std::array<bool, kRingLeaves>& taken, uint32_t page);

}  // namespace detip::native::modding::packets
