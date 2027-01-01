#pragma once

// ground drawing, native only: what the ground's draw needs to show the mods' grounds
// (docs/native_fabric_packets.md 4), from the ground's layer and the packets' looks.

#include <cstdint>
#include <memory>

#include "game/modding/packets/ground_layer.h"
#include "render/terrain/ground_surfaces.h"

namespace detip::native::modding::packets {

// The mods' grounds that lie on a ground in this tick; null when there is none to show, and the ground is drawn as the
// game draws it. Any of the game's drawing threads.
std::shared_ptr<const render::terrain::GroundSurfaces> GroundSurfacesOf(const Ground* ground, uint32_t tick);

// A garden was left: the looks it used are given back, of which a garden can show 127. Only the game thread.
void ForgetGroundLooks();

}  // namespace detip::native::modding::packets
