#pragma once

// packet owning, native only: which of the mods' packets the garden's player has (docs/native_fabric_packets.md 7). One that
// is not sold in the shop is every player's; one that is belongs to the gardens it was bought in, and is kept in their
// saves by its path, its mod loaded or not. The game's own packets are owned by the game's rule (player_tool.cpp).
//
// Game thread.

#include <string>
#include <string_view>
#include <vector>

#include "game/modding/packets/packets.h"

namespace detip::native::modding::packets {

// Whether a mod's packet is the player's.
bool IsOwned(const Packet& packet);
// Bought: the player's from now on.
void Own(const Packet& packet);
// The mods' packets the player has, in the order of Packets(). None without mods.
std::vector<const Packet*> OwnedPackets();

// The part of a garden's save: {"format": 1, "owned": ["ModelProbe/PrizeSand"]}, empty for none.
std::string SaveOwned();
// What a garden's save has of it, in place of what was owned before; empty for a garden with none.
void RestoreOwned(std::string_view text);

}  // namespace detip::native::modding::packets
