#pragma once

// Packets, native only: the grounds a player pours, the game's four (short grass, long grass, sand and snow) and the ones
// mods add as "packet" assets (docs/native_fabric_packets.md). A mod's packet is a variant of one of the game's, its base:
// the simulation pours, grows and counts it as that one, and only what it is drawn with, sold for and called is its own.
//
// Where a mod's packet lies is kept beside the diggable surface by its number here (ground_layer.h). The numbers hold
// for one run of the game only, as mods load once at its start; a save or a message names the packet by its path.
//
// Game thread, but what Packets gives never changes once the mods have loaded.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace detip::native::modding::packets {

// The game's packet one is a variant of.
enum class Base : uint8_t { kGrass, kLongGrass, kSand, kSnow };
inline constexpr size_t kBaseCount = 4;
inline constexpr std::array<Base, kBaseCount> kBases = {Base::kGrass, Base::kLongGrass, Base::kSand, Base::kSnow};

// How a packet's ground looks where it lies. What is left empty is its base's.
struct Look {
  // Sand and snow: the Texture assets of its colour and its normal map, and how often they repeat against the game's.
  std::string colour;
  std::string normal;
  float uvScale = 1.0f;
  // Short and long grass: the colour the blades take on average and, for short grass, the one at their tips, 0xRRGGBB.
  std::optional<uint32_t> bladeColour;
  std::optional<uint32_t> tipColour;
  // What it gives out of its own at any hour, times its strength: for sand and snow a picture of it (a Texture asset), a
  // colour or both; for grass a colour, 0xRRGGBB.
  std::string glow;
  std::optional<uint32_t> glowColour;
  float glowStrength = 1.0f;

  bool Glows() const { return glowStrength > 0.0f && (!glow.empty() || glowColour); }
  // Whether nothing of it is its own.
  bool IsBases() const { return colour.empty() && normal.empty() && !bladeColour && !tipColour && !Glows(); }
};

struct Packet {
  std::string path;  // "TiP/Sand", "ModelProbe/RedSand"
  std::string mod;   // empty for the game's own
  std::string name;
  std::string help;
  std::string icon;  // a Texture asset, empty for its base's
  Base base = Base::kGrass;
  Look look;
  bool soldInShop = false;  // bought at `level` for `price`; otherwise every player has it
  int32_t level = 0;
  int32_t price = 0;
  float order = 0.0f;
  // Its number in a ground layer: 0 for the game's own, whose ground needs no layer, and from 1 in the list's order.
  uint16_t surface = 0;
};

// The packet asset type with its enums and looks. Before any mod is read, and before the types that name a packet.
void Declare();

// The packets from the assets that loaded, in place of the ones before.
void ReadPackets();

// Every packet: the game's own, then the mods' by load order, each mod's by their `order` and then by path.
std::span<const Packet> Packets();
// A packet by its path, upper and lower case alike; null for none.
const Packet* FindPacket(std::string_view path);
// The mod's packet a ground layer's number stands for; null for 0 and for a number no packet has.
const Packet* PacketOfSurface(uint16_t surface);
// The number of a packet a save or a message names by its path: 0 for the game's own. A path no packet has (its mod is
// missing or off) gets a number too, which stands for no packet but keeps the path, to be saved again.
uint16_t SurfaceOfPath(std::string_view path);
// The path a number was given for, its packet loaded or not; empty for 0 and for a number nothing has.
std::string_view PathOfSurface(uint16_t surface);

// A base's name in files and saves ("LongGrass").
std::string_view NameOf(Base base);

}  // namespace detip::native::modding::packets
