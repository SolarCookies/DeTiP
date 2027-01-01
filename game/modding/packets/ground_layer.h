#pragma once

// ground layer, native only: which packet's ground lies at each vertex of a diggable surface
// (docs/native_fabric_packets.md 6.1). The surface's own fields say how much short grass, long grass, sand and snow a
// vertex has; the layer beside them says, for each of the four, whose it is: 0 for the game's own, or a mod's packet by
// its number (Packet::surface). The game's fields and every rule that reads them stay as they are.
//
// A surface has no layer until a mod's packet is poured on it, and until then nothing here does anything. A number counts
// only while its field is above 0 (SurfaceAt), so ground dug up, burnt or covered needs no telling. What makes a field
// rise is told: the brushes and the moulds hold a FieldWrite over the vertices they write, and a rise belongs to the
// packet being poured (PourScope), or to the game when none is.
//
// Game thread.

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "game/diggablesurface/diggablesurface_types.h"
#include "game/modding/packets/packets.h"

namespace detip::native::modding::packets {

using Ground = diggablesurface::diggablesurfaceInst_s;

class GroundLayer {
 public:
  uint16_t Get(Base base, uint32_t vertex) const { return surfaces_[static_cast<size_t>(base)][vertex]; }
  void Set(Base base, uint32_t vertex, uint16_t surface);
  // GroundFingerprint's number, worked out again only once something was set since.
  uint32_t Fingerprint() const;

 private:
  std::array<std::array<uint16_t, diggablesurface::kGridVertices>, kBaseCount> surfaces_{};
  mutable std::optional<uint32_t> fingerprint_;  // empty while it is not known
};

// How much of a base's ground each vertex has, 0 for none: the field it is drawn and counted by.
const float* FieldOf(const diggablesurface::diggableSurfaceField_s& fields, Base base);

// The layer of a ground; null when no mod's packet was poured on it.
const GroundLayer* LayerOf(const Ground* ground);
// Whose ground of a base lies at a vertex: 0 for the game's own and where there is none of the base.
uint16_t SurfaceAt(const Ground* ground, Base base, uint32_t vertex);
// The layer of a ground, an empty one made when it has none: for what brings a saved or a sent ground back.
GroundLayer& MakeLayer(const Ground* ground);
// The ground's fields were written as a whole (made, loaded, copied) or are gone: all it has is the game's own.
void ForgetLayer(const Ground* ground);

// What a recording's fingerprint takes of a ground (game/replay/replay_fingerprint.h): which packet's path is noted at
// which vertices, the same number in every run whatever numbers the packets have in it; 0 where no mod's packet is.
uint32_t GroundFingerprint(const Ground* ground);

// While one lives, what the ground gains of the packet's base is the packet's.
class PourScope {
 public:
  explicit PourScope(const Packet& packet);
  ~PourScope();
  PourScope(const PourScope&) = delete;
  PourScope& operator=(const PourScope&) = delete;

 private:
  const Packet* outer_;
};

// The vertices a writer may change, inclusive.
struct VertexBox {
  int32_t x0 = 0;
  int32_t z0 = 0;
  int32_t x1 = 0;
  int32_t z1 = 0;
};

// A brush that pours: its centre measured from the grid's corner (the garden's half width added) and its radius, in
// world units, and the bases it adds. Ground already as full as it gets does not rise under it, and becomes the
// poured packet's all the same.
struct PourDisc {
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
  std::array<bool, kBaseCount> bases{};
};

// Held by a writer of the fields from before its first change until after its last: records whose the ground is that it
// left in the box. Does nothing on a ground without a layer while no mod's packet is poured.
class FieldWrite {
 public:
  FieldWrite(Ground* ground, const VertexBox& box, const std::optional<PourDisc>& disc = std::nullopt);
  ~FieldWrite();
  FieldWrite(const FieldWrite&) = delete;
  FieldWrite& operator=(const FieldWrite&) = delete;

 private:
  void Record(GroundLayer& layer, Base base) const;

  Ground* ground_ = nullptr;  // null when there is nothing to record
  VertexBox box_;
  std::optional<PourDisc> disc_;
  std::array<std::vector<float>, kBaseCount> before_;  // each base's field over the box
};

}  // namespace detip::native::modding::packets
