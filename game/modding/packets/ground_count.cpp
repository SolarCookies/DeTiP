#include "game/modding/packets/ground_count.h"

#include <array>

#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"

namespace detip::native::modding::packets {

namespace {

// The tag the game counts a vertex of a base's ground by, in the order of Base.
constexpr std::array<uint32_t, kBaseCount> kSurfaceTag = {diggablesurface::kSurfaceGrass, diggablesurface::kSurfaceLongGrass, diggablesurface::kSurfaceSand, diggablesurface::kSurfaceSnow};

// The number of the packet whose ground is topmost at a vertex; 0 for the game's own.
uint16_t TopmostAt(const Ground* ground, int32_t x, int32_t z) {
  const uint32_t tag = diggablesurface::diggablesurfaceInstGetSurfaceTypeAtVertex(ground, x, z);
  for (const Base base : kBases) {
    if (kSurfaceTag[static_cast<size_t>(base)] == tag) {
      return SurfaceAt(ground, base, static_cast<uint32_t>(x * diggablesurface::kVertices + z));
    }
  }
  return 0;
}

}  // namespace

std::vector<GroundCount> CountGround(const Ground* ground) {
  std::vector<GroundCount> counts;
  if (LayerOf(ground) == nullptr) {
    return counts;
  }
  for (const Packet& packet : Packets()) {
    if (packet.surface != 0) {
      counts.push_back({.packet = &packet});
    }
  }
  for (int32_t x = 0; x < diggablesurface::kVertices; ++x) {
    for (int32_t z = 0; z < diggablesurface::kVertices; ++z) {
      // The packets' numbers run from 1 in their order; one above theirs is a missing mod's.
      if (const uint16_t surface = TopmostAt(ground, x, z); surface != 0 && surface <= counts.size()) {
        ++counts[surface - 1].vertices;
      }
    }
  }
  std::erase_if(counts, [](const GroundCount& count) { return count.vertices == 0; });
  for (GroundCount& count : counts) {
    count.share = static_cast<float>(count.vertices) / static_cast<float>(diggablesurface::kGridVertices);
  }
  return counts;
}

}  // namespace detip::native::modding::packets
