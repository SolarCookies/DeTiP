#pragma once

// packet things, native only: the mods' packets a shop sells, as things of the game (docs/native_fabric_packets.md 7). Each
// has a tag of its own in the packets' class, modelled on its base's, with a record that has its name, price and icon. So the
// shop shows it, prices it with its daily prices and sales, and takes the money for it as for any other of its things. A
// packet every player has from the start needs none of it and has no tag.

#include <cstdint>
#include <vector>

#include "game/modding/packets/packets.h"
#include "game/tags/tags.h"

namespace detip::native::modding::packets {

// The features' tags step: the packets are read, and the tags of those sold added.
void AddTags(std::vector<tags::ModTag>& tags);
// The features' makeAssets step: their records and texts, and a row for each in the shops.
void MakeThings();

// The mod's packet a tag stands for; null for a tag of the game and for any other.
const Packet* PacketOfTag(int32_t tag);

}  // namespace detip::native::modding::packets
