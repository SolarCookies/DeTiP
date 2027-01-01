#include "game/modding/packets/ground_drawing.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/report.h"
#include "game/modding/packets/ground_pictures.h"
#include "game/modding/packets/packets.h"

namespace detip::native::modding::packets {

namespace {

using render::terrain::GroundLook;
using render::terrain::GroundSurfaces;

constexpr int32_t kAcross = static_cast<int32_t>(render::terrain::kGridVertices);
constexpr size_t kVertexCount = diggablesurface::kGridVertices;
// The vertices one pixel's taps may read from its first texel on, along each axis (render_terrain_surfaces.hlsli).
constexpr int32_t kFirstTap = -1;
constexpr int32_t kLastTap = 2;

// Whose ground of a base each vertex has, by Packet::surface and in the ground's own order (x * 129 + z): 0 the game's,
// kNoGround where there is none of the base.
constexpr uint16_t kNoGround = 0xFFFF;
using Owners = std::array<uint16_t, kVertexCount>;

size_t VertexAt(int32_t x, int32_t z) {
  return static_cast<size_t>(x * kAcross + z);
}

// Where a vertex lies in a GroundSurfaces::Map.
size_t TexelAt(int32_t x, int32_t z) {
  return static_cast<size_t>(z * kAcross + x) * 4;
}

std::vector<std::filesystem::path> AllPictures() {
  std::vector<std::filesystem::path> files;
  for (const Packet& packet : Packets()) {
    for (const std::string& texture : {packet.look.colour, packet.look.normal, packet.look.glow}) {
      if (const auto file = texture.empty() ? std::nullopt : fabric::content::TexturePictureOf(texture)) {
        files.push_back(*file);
      }
    }
  }
  return files;
}

// What a look gives out of its own, its strength in it, by red, green and blue; black for none.
std::array<float, 3> GlowOf(const Look& look) {
  if (!look.Glows()) {
    return {};
  }
  const uint32_t colour = look.glowColour.value_or(0xFFFFFF);  // a glow picture alone shows as it is
  const float scale = std::min(look.glowStrength, GroundSurfaces::kMostGlow) / 255.0f;
  return {static_cast<float>(colour >> 16 & 0xFF) * scale, static_cast<float>(colour >> 8 & 0xFF) * scale, static_cast<float>(colour & 0xFF) * scale};
}

// The same as a colour of GroundSurfaces::tints, over the strongest glow; none for a look that does not glow.
std::optional<uint32_t> GlowTintOf(const Look& look) {
  if (!look.Glows()) {
    return std::nullopt;
  }
  uint32_t tint = 0;
  for (const float channel : GlowOf(look)) {
    tint = tint << 8 | static_cast<uint32_t>(channel / GroundSurfaces::kMostGlow * 255.0f + 0.5f);
  }
  return tint;
}

// The entry of GroundSurfaces::ids of a vertex: its row, and whether every vertex with some of the base that the taps
// starting here reach has the same one, which then is the entry's even where the vertex itself has none.
uint8_t EntryOf(const Owners& owners, const std::map<uint16_t, uint8_t>& rows, int32_t x, int32_t z) {
  uint16_t shared = kNoGround;
  for (int32_t tx = std::max(x + kFirstTap, 0); tx <= std::min(x + kLastTap, kAcross - 1); ++tx) {
    for (int32_t tz = std::max(z + kFirstTap, 0); tz <= std::min(z + kLastTap, kAcross - 1); ++tz) {
      const uint16_t owner = owners[VertexAt(tx, tz)];
      if (owner == kNoGround) {
        continue;
      }
      if (shared != kNoGround && shared != owner) {
        const uint16_t own = owners[VertexAt(x, z)];
        return own != kNoGround ? rows.at(own) : 0;
      }
      shared = owner;
    }
  }
  return static_cast<uint8_t>((shared != kNoGround ? rows.at(shared) : 0) | GroundSurfaces::kSharedByCell);
}

// A colour of the mods' grass at a vertex, times its share of it.
struct TintSum {
  std::array<uint32_t, 4> rgba{};
  uint32_t vertices = 0;

  void Add(std::optional<uint32_t> colour) {
    ++vertices;
    if (colour) {
      rgba[0] += *colour >> 16 & 0xFF;
      rgba[1] += *colour >> 8 & 0xFF;
      rgba[2] += *colour & 0xFF;
      rgba[3] += 0xFF;
    }
  }
};

// One of GroundSurfaces::tints: each vertex's colour by whose grass it has, and between the grass its neighbours' mean.
void WriteTint(const Owners& owners, const std::map<uint16_t, std::optional<uint32_t>>& colours, GroundSurfaces::Map& map) {
  for (int32_t x = 0; x < kAcross; ++x) {
    for (int32_t z = 0; z < kAcross; ++z) {
      TintSum sum;
      if (const uint16_t owner = owners[VertexAt(x, z)]; owner != kNoGround) {
        sum.Add(colours.at(owner));
      } else {
        for (int32_t nx = std::max(x - 1, 0); nx <= std::min(x + 1, kAcross - 1); ++nx) {
          for (int32_t nz = std::max(z - 1, 0); nz <= std::min(z + 1, kAcross - 1); ++nz) {
            if (const uint16_t neighbour = owners[VertexAt(nx, nz)]; neighbour != kNoGround) {
              sum.Add(colours.at(neighbour));
            }
          }
        }
      }
      for (size_t channel = 0; sum.vertices != 0 && channel < sum.rgba.size(); ++channel) {
        map[TexelAt(x, z) + channel] = static_cast<uint8_t>(sum.rgba[channel] / sum.vertices);
      }
    }
  }
}

class GroundDrawing {
 public:
  std::shared_ptr<const GroundSurfaces> Of(const Ground* ground, uint32_t tick) {
    const GroundLayer* const layer = LayerOf(ground);
    if (layer == nullptr) {
      return nullptr;
    }
    const std::lock_guard lock(mutex_);
    if (ground != ground_ || tick != tick_) {
      Update(*ground, *layer);
      ground_ = ground;
      tick_ = tick;
    }
    return shown_;
  }

  // Gives the rows and layers back, so that the next garden's packets have all of them.
  void ForgetLooks() {
    const std::lock_guard lock(mutex_);
    made_ = false;
    ground_ = nullptr;
    shown_ = nullptr;
    row_of_.clear();
    looks_.assign(1, GroundLook{});
    layer_of_.clear();
    pictures_.clear();
    waiting_.clear();
    reader_ = nullptr;
    ++looks_serial_;
  }

 private:
  void Update(const Ground& ground, const GroundLayer& layer) {
    std::array<Owners, kBaseCount> owners;
    for (const Base base : kBases) {
      const float* const amounts = FieldOf(ground.field, base);
      Owners& ofBase = owners[static_cast<size_t>(base)];
      for (uint32_t vertex = 0; vertex < kVertexCount; ++vertex) {
        ofBase[vertex] = amounts[vertex] > 0.0f ? layer.Get(base, vertex) : kNoGround;
      }
    }
    const bool gained = TakePictures();
    if (!gained && made_ && owners == owners_) {
      return;
    }
    owners_ = owners;
    made_ = true;
    shown_ = Make();
  }

  std::shared_ptr<const GroundSurfaces> Make() {
    auto surfaces = std::make_shared<GroundSurfaces>();
    AddCover(*surfaces, Base::kSand);
    AddCover(*surfaces, Base::kSnow);
    AddGrass(*surfaces, Base::kGrass);
    AddGrass(*surfaces, Base::kLongGrass);
    if (surfaces->bases == 0) {
      return nullptr;
    }
    surfaces->maps_serial = ++maps_serial_;
    surfaces->looks = looks_;
    surfaces->pictures = pictures_;
    surfaces->looks_serial = looks_serial_;
    return surfaces;
  }

  // Whose ground of a base lies there, each once.
  std::set<uint16_t> OwnersOf(Base base) const {
    const Owners& owners = owners_[static_cast<size_t>(base)];
    std::set<uint16_t> lying;
    uint16_t last = kNoGround;
    for (const uint16_t owner : owners) {
      if (owner != last && owner != kNoGround) {
        lying.insert(owner);
      }
      last = owner;
    }
    return lying;
  }

  // Sand or snow: the row of each vertex's look.
  void AddCover(GroundSurfaces& surfaces, Base base) {
    std::map<uint16_t, uint8_t> rows;
    for (const uint16_t owner : OwnersOf(base)) {
      rows[owner] = RowOf(owner, base);
    }
    if (std::ranges::all_of(rows, [](const auto& row) { return row.second == 0; })) {
      return;
    }
    const auto channel = static_cast<uint32_t>(base);
    surfaces.bases |= 1u << channel;
    if (std::ranges::any_of(rows, [this](const auto& row) { return std::ranges::any_of(looks_[row.second].glow, [](float light) { return light > 0.0f; }); })) {
      surfaces.glowing |= 1u << channel;
    }
    for (int32_t x = 0; x < kAcross; ++x) {
      for (int32_t z = 0; z < kAcross; ++z) {
        surfaces.ids[TexelAt(x, z) + channel] = EntryOf(owners_[channel], rows, x, z);
      }
    }
  }

  // Short or long grass: the colours of each vertex's.
  void AddGrass(GroundSurfaces& surfaces, Base base) const {
    using Colours = std::map<uint16_t, std::optional<uint32_t>>;
    Colours roots;
    Colours tips;
    Colours glows;
    for (const uint16_t owner : OwnersOf(base)) {
      const Packet* const packet = PacketOfSurface(owner);
      const Look look = packet != nullptr && packet->base == base ? packet->look : Look{};
      roots[owner] = look.bladeColour;
      tips[owner] = look.tipColour ? look.tipColour : look.bladeColour;
      glows[owner] = GlowTintOf(look);
    }
    const auto any = [](const Colours& colours) { return std::ranges::any_of(colours, [](const auto& colour) { return colour.second.has_value(); }); };
    if (!any(tips) && !any(glows)) {
      return;
    }
    const auto channel = static_cast<uint32_t>(base);
    surfaces.bases |= 1u << channel;
    if (any(glows)) {
      surfaces.glowing |= 1u << channel;
      WriteTint(owners_[channel], glows, surfaces.tints[base == Base::kLongGrass ? GroundSurfaces::kLongGrassGlow : GroundSurfaces::kGrassGlow]);
    }
    if (base == Base::kLongGrass) {
      WriteTint(owners_[channel], roots, surfaces.tints[GroundSurfaces::kLongGrass]);
    } else {
      WriteTint(owners_[channel], roots, surfaces.tints[GroundSurfaces::kGrassRoot]);
      WriteTint(owners_[channel], tips, surfaces.tints[GroundSurfaces::kGrassTip]);
    }
  }

  // The row of a packet's look, given at the first sight of it: 0 when nothing of it is its own, when it is not loaded,
  // and when it is a packet of another base now than it was as this ground was saved.
  uint8_t RowOf(uint16_t surface, Base base) {
    if (surface == 0) {
      return 0;
    }
    const Packet* const packet = PacketOfSurface(surface);
    if (packet != nullptr && packet->base != base) {
      return 0;
    }
    if (const auto found = row_of_.find(surface); found != row_of_.end()) {
      return found->second;
    }
    uint8_t row = 0;
    if (packet != nullptr && !packet->look.IsBases()) {
      if (looks_.size() < GroundSurfaces::kMostLooks) {
        row = static_cast<uint8_t>(looks_.size());
        GroundLook& look = looks_.emplace_back();
        look.uv_scale = packet->look.uvScale > 0.0f ? packet->look.uvScale : 1.0f;
        std::ranges::copy(GlowOf(packet->look), look.glow);
        look.glow_layer = packet->look.glow.empty() ? 0.0f : -1.0f;
        AskFor(*packet, packet->look.colour, row, &GroundLook::colour_layer);
        AskFor(*packet, packet->look.normal, row, &GroundLook::normal_layer);
        AskFor(*packet, packet->look.glow, row, &GroundLook::glow_layer);
        ++looks_serial_;
      } else {
        fabric::Warn(packet->mod, packet->path, "more than {} packets' grounds were poured in this garden, so the game's own shows for it", GroundSurfaces::kMostLooks - 1);
      }
    }
    row_of_[surface] = row;
    return row;
  }

  // Has a look show a picture once it is read; the game's own shows until then, and for good when it cannot be.
  void AskFor(const Packet& packet, const std::string& texture, uint8_t row, float GroundLook::*member) {
    if (texture.empty()) {
      return;
    }
    std::string why;
    const std::optional<std::filesystem::path> file = fabric::content::TexturePictureOf(texture, &why);
    if (!file) {
      return;  // the packet's own warning said so as it loaded
    }
    const auto [layer, fresh] = layer_of_.try_emplace(*file, static_cast<uint32_t>(pictures_.size()));
    waiting_.push_back({.layer = layer->second, .row = row, .member = member});
    if (!fresh) {
      return;
    }
    pictures_.push_back(nullptr);
    if (reader_ == nullptr) {
      reader_ = std::make_unique<GroundPictureReader>(AllPictures());
    }
    reader_->Ask(layer->second, *file);
  }

  // Lets the looks show the pictures read since the last tick; whether any does.
  bool TakePictures() {
    if (waiting_.empty() || reader_ == nullptr) {
      return false;
    }
    for (auto& [layer, picture] : reader_->TakeRead()) {
      pictures_[layer] = std::move(picture);
    }
    const auto show = [this](const Waiting& waiting) {
      if (pictures_[waiting.layer] == nullptr) {
        return false;
      }
      looks_[waiting.row].*waiting.member = static_cast<float>(waiting.layer + 1);
      return true;
    };
    if (std::erase_if(waiting_, show) == 0) {
      return false;
    }
    ++looks_serial_;
    return true;
  }

  // A look's picture not read yet.
  struct Waiting {
    uint32_t layer = 0;
    uint8_t row = 0;
    float GroundLook::*member = nullptr;
  };

  std::mutex mutex_;
  const Ground* ground_ = nullptr;
  uint32_t tick_ = 0;
  std::shared_ptr<const GroundSurfaces> shown_;
  // What shown_ was made from.
  std::array<Owners, kBaseCount> owners_{};
  bool made_ = false;
  uint64_t maps_serial_ = 0;
  // Given out once in a garden's visit (render/terrain/ground_surfaces.h).
  std::map<uint16_t, uint8_t> row_of_;  // by Packet::surface
  std::vector<GroundLook> looks_{GroundLook{}};  // row 0: the game's own
  std::map<std::filesystem::path, uint32_t> layer_of_;
  std::vector<GroundPictureReader::Picture> pictures_;  // by layer
  uint64_t looks_serial_ = 1;
  std::vector<Waiting> waiting_;
  std::unique_ptr<GroundPictureReader> reader_;
};

}  // namespace

namespace {

GroundDrawing& Drawing() {
  static GroundDrawing drawing;
  return drawing;
}

}  // namespace

std::shared_ptr<const GroundSurfaces> GroundSurfacesOf(const Ground* ground, uint32_t tick) {
  return Drawing().Of(ground, tick);
}

void ForgetGroundLooks() {
  Drawing().ForgetLooks();
}

}  // namespace detip::native::modding::packets
