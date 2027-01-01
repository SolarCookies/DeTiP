#pragma once

// pour, native only: a packet's ground poured without its tool, for tests and later for the mods' scripts
// (docs/native_fabric_packets.md 6.1): the brushes the game's packet pours with, and the packet recorded as whose ground it
// is. Game thread.

#include "game/modding/packets/ground_layer.h"

namespace detip::native::modding::packets {

// The packet poured over the ground within the radius of (x, z), in world units: to the full in one stroke, as the
// packet tool does it over the frames it is held there.
void Pour(Ground* ground, const Packet& packet, float x, float z, float radius);

}  // namespace detip::native::modding::packets
