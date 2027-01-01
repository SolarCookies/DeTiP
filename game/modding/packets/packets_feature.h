#pragma once

// packets feature, native only: what ties the packets to the game (modding_features.h): their asset type, the assets the
// game reads for them, and what a garden's save keeps of them. Their tags are packet_things.h's.

#include <string_view>

namespace detip::native::modding::packets {

// The packet asset type and the garden's save parts. Before any mod is read.
void DeclareFeature();
// Their icons as textures of the game, and the things of those a shop sells.
void MakeAssets();
// The garden was left: what its drawing gave out is given back.
void WorldLeft(std::string_view world);

}  // namespace detip::native::modding::packets
