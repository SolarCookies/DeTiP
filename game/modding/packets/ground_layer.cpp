#include "game/modding/packets/ground_layer.h"

#include <bit>
#include <cmath>
#include <map>
#include <memory>

#include "fabric/names.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/replay/replay_stream.h"

namespace detip::native::modding::packets {

namespace {

using diggablesurface::diggableSurfaceField_s;
using diggablesurface::kGridVertices;
namespace constant = diggablesurface::constant;

constexpr int32_t kAcross = 129;
constexpr int32_t kLast = kAcross - 1;
static_assert(kAcross * kAcross == kGridVertices);

// As full as a brush makes a field, and the height below which grass takes no more (diggablesurface_grass.cpp).
constexpr float kFullGrass = std::bit_cast<float>(0x3F8020C5u);  // 1.001
constexpr float kFullCover = 1.0f;
constexpr float kUnderwater = -2.5f;

std::map<const Ground*, std::unique_ptr<GroundLayer>> gLayers;
const Packet* gPoured = nullptr;  // the packet being poured, null for none

uint32_t VertexAt(int32_t x, int32_t z) {
  return static_cast<uint32_t>(x * kAcross + z);
}

GroundLayer* FindLayer(const Ground* ground) {
  const auto found = gLayers.find(ground);
  return found != gLayers.end() ? found->second.get() : nullptr;
}

uint16_t PouredSurface(Base base) {
  return gPoured != nullptr && gPoured->base == base ? gPoured->surface : 0;
}

// A packet's path as every run hashes it, however its mod or a save writes its letters.
uint32_t PathHash(uint16_t surface) {
  const std::string path = fabric::Lower(PathOfSurface(surface));
  replay::Hash32 hash;
  hash.Add(path.data(), path.size());
  return hash.Value();
}

// Whether the vertex is in the disc, by the brushes' own arithmetic (diggablesurfaceSandAndSnow_meApplyBrush).
bool InDisc(const Ground& ground, const PourDisc& disc, int32_t x, int32_t z) {
  const float width = ground.width;
  const float toGrid = constant::kVerticesPerSide / width;
  const float cellSize = width * constant::kOneOverGridVertices;
  const float fz = static_cast<float>(z) - disc.z * toGrid + 0.5f;
  const float fx = static_cast<float>(x) - disc.x * toGrid + 0.5f;
  return std::sqrt(fx * fx + fz * fz) * cellSize < disc.radius;
}

// Whether a brush pouring the base would have added to the vertex, had its field not been full.
bool PouredWhenFull(const diggableSurfaceField_s& fields, Base base, int32_t x, int32_t z) {
  const uint32_t vertex = VertexAt(x, z);
  if (fields.mudField[vertex] > 0.0f) {
    return false;
  }
  const float value = FieldOf(fields, base)[vertex];
  if (base == Base::kGrass || base == Base::kLongGrass) {
    return value >= kFullGrass && fields.driedGroundField[vertex] == 0.0f && !(fields.heightField[vertex] < kUnderwater);
  }
  return value >= kFullCover && x != 0 && z != 0 && x != kLast && z != kLast;
}

}  // namespace

void GroundLayer::Set(Base base, uint32_t vertex, uint16_t surface) {
  uint16_t& held = surfaces_[static_cast<size_t>(base)][vertex];
  if (held != surface) {
    held = surface;
    fingerprint_.reset();
  }
}

uint32_t GroundLayer::Fingerprint() const {
  if (fingerprint_) {
    return *fingerprint_;
  }
  replay::Hash32 hash;
  std::map<uint16_t, uint32_t> paths;
  for (const Base base : kBases) {
    for (uint32_t vertex = 0; vertex < kGridVertices; ++vertex) {
      const uint16_t surface = Get(base, vertex);
      if (surface == 0) {
        continue;
      }
      const auto [path, fresh] = paths.try_emplace(surface);
      if (fresh) {
        path->second = PathHash(surface);
      }
      hash.Add(static_cast<uint32_t>(base) * kGridVertices + vertex);
      hash.Add(path->second);
    }
  }
  fingerprint_ = paths.empty() ? 0 : hash.Value() | 1u;
  return *fingerprint_;
}

const float* FieldOf(const diggableSurfaceField_s& fields, Base base) {
  switch (base) {
    case Base::kGrass:
      return fields.grassLengthField;
    case Base::kLongGrass:
      return fields.longGrassLengthField;
    case Base::kSand:
      return fields.sandField;
    case Base::kSnow:
      return fields.snowField;
  }
  return nullptr;
}

const GroundLayer* LayerOf(const Ground* ground) {
  return FindLayer(ground);
}

uint16_t SurfaceAt(const Ground* ground, Base base, uint32_t vertex) {
  const GroundLayer* const layer = FindLayer(ground);
  return layer != nullptr && FieldOf(ground->field, base)[vertex] > 0.0f ? layer->Get(base, vertex) : 0;
}

GroundLayer& MakeLayer(const Ground* ground) {
  std::unique_ptr<GroundLayer>& layer = gLayers[ground];
  if (layer == nullptr) {
    layer = std::make_unique<GroundLayer>();
  }
  return *layer;
}

void ForgetLayer(const Ground* ground) {
  gLayers.erase(ground);
}

uint32_t GroundFingerprint(const Ground* ground) {
  const GroundLayer* const layer = FindLayer(ground);
  return layer != nullptr ? layer->Fingerprint() : 0;
}

PourScope::PourScope(const Packet& packet) : outer_(gPoured) {
  gPoured = &packet;
}

PourScope::~PourScope() {
  gPoured = outer_;
}

FieldWrite::FieldWrite(Ground* ground, const VertexBox& box, const std::optional<PourDisc>& disc) : box_(box), disc_(disc) {
  const bool poursMods = gPoured != nullptr && gPoured->surface != 0;
  if (!poursMods && FindLayer(ground) == nullptr) {
    return;
  }
  ground_ = ground;
  for (const Base base : kBases) {
    const float* const field = FieldOf(ground->field, base);
    std::vector<float>& before = before_[static_cast<size_t>(base)];
    before.reserve(static_cast<size_t>((box.x1 - box.x0 + 1) * (box.z1 - box.z0 + 1)));
    for (int32_t x = box.x0; x <= box.x1; ++x) {
      before.insert(before.end(), field + VertexAt(x, box.z0), field + VertexAt(x, box.z1) + 1);
    }
  }
}

FieldWrite::~FieldWrite() {
  if (ground_ == nullptr) {
    return;
  }
  GroundLayer& layer = MakeLayer(ground_);
  for (const Base base : kBases) {
    Record(layer, base);
  }
}

void FieldWrite::Record(GroundLayer& layer, Base base) const {
  const diggableSurfaceField_s& fields = ground_->field;
  const float* const field = FieldOf(fields, base);
  const uint16_t poured = PouredSurface(base);
  const bool pours = disc_ && disc_->bases[static_cast<size_t>(base)];
  auto before = before_[static_cast<size_t>(base)].begin();
  for (int32_t x = box_.x0; x <= box_.x1; ++x) {
    for (int32_t z = box_.z0; z <= box_.z1; ++z, ++before) {
      const uint32_t vertex = VertexAt(x, z);
      const float after = field[vertex];
      if (!(after > 0.0f)) {
        layer.Set(base, vertex, 0);
      } else if (after > *before || (pours && after == *before && PouredWhenFull(fields, base, x, z) && InDisc(*ground_, *disc_, x, z))) {
        layer.Set(base, vertex, poured);
      }
    }
  }
}

}  // namespace detip::native::modding::packets
