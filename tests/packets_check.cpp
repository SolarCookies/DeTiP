// packets_check: the mods' packets and whose ground lies where (docs/native_fabric_packets.md 2, 4 and 6.1), without a window:
//
// * packets written here load with every value their files hold and the default of every one they leave out, in their
//   order, and what is doubtful about one is said while it loads all the same;
// * the ground layer follows the fields as the game's writers change them: a pour, a pour over full ground, the other
//   packets' brushes, moulds, digging, and a ground made again;
// * a recording's fingerprint tells grounds apart by their packets' paths and has nothing of a ground without any;
// * a garden's save has every vertex's packet and gives it back, the ones whose mod is missing with them;
// * a ground picture keeps its texels at its own size, repeats across its edges at another, and has every smaller level;
// * what the ground's shader is given names the ground at every vertex a mod's packet lies on, and nothing without one;
// * ground that glows lights from every cell it lies in, as far as it shows there;
// * a packet of the shop is the player's once bought, and stays bought in the garden's save with its mod missing;
// * every packet the player has is on one leaf of one page of the packet ring, clear of the game's own.
//
// Usage: packets_check [<folder of mods>]. With the old build's mods in the folder (ModelProbe and MenuSigns) their twelve
// packets are held against what their files say. Exits 0 when everything holds, 1 when anything does not.

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <stb_image_write.h>

#include "fabric/content/content.h"
#include "fabric/fabric.h"
#include "fabric/report.h"
#include "game/modding/packets/ground_drawing.h"
#include "game/modding/packets/ground_layer.h"
#include "game/modding/packets/ground_pictures.h"
#include "game/modding/packets/ground_save.h"
#include "game/modding/packets/packet_owning.h"
#include "game/modding/packets/packet_ring.h"
#include "game/modding/packets/packets.h"
#include "render/terrain/ground_emitters.h"

namespace {

namespace fs = std::filesystem;
namespace fabric = detip::native::fabric;
namespace packets = detip::native::modding::packets;
namespace terrain = detip::native::render::terrain;
using packets::Base;

int gFailures = 0;

void Check(bool holds, std::string_view what) {
  if (!holds) {
    ++gFailures;
    std::printf("FAILED: %.*s\n", int(what.size()), what.data());
  }
}

void Write(const fs::path& file, std::string_view text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

// A square picture, each texel its column in red, its row in green and `blue`.
void WritePicture(const fs::path& file, int side, uint8_t blue) {
  std::vector<uint8_t> rgb;
  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      rgb.insert(rgb.end(), {uint8_t(x), uint8_t(y), blue});
    }
  }
  fs::create_directories(file.parent_path());
  std::ofstream stream(file, std::ios::binary);
  const auto write = [](void* to, void* bytes, int size) { static_cast<std::ofstream*>(to)->write(static_cast<const char*>(bytes), size); };
  stbi_write_png_to_func(write, &stream, side, side, 3, rgb.data(), side * 3);
}

void WriteTestMod(const fs::path& mods) {
  const fs::path content = mods / "Test" / "content";
  Write(mods / "Test" / "mod.toml", "name = \"Test\"\nversion = \"1.0.0\"\n");
  Write(content / "Colour.json", R"({"asset": "texture"})");
  WritePicture(content / "Colour.png", 32, 200);
  Write(content / "Bumps.json", R"({"asset": "texture"})");
  WritePicture(content / "Bumps.png", 64, 100);
  Write(content / "Full.json", R"({"asset": "packet", "base": "Snow", "name": "Full", "help": "All of it", "icon": "Test/Colour", "look": {"colour": "Test/Colour", "normal": "Test/Bumps", "uv_scale": 2.5}, "unlock": "Shop", "level": 7, "price": 90, "order": 3})");
  Write(content / "Bare.json", R"({"asset": "packet"})");
  Write(content / "First.json", R"({"asset": "packet", "base": "Sand", "order": -1, "look": {"colour": "Test/Colour"}})");
  Write(content / "Second.json", R"({"asset": "packet", "base": "Sand", "level": 5, "look": {"colour": "Test/Bumps"}})");
  Write(content / "BadColour.json", R"({"asset": "packet", "base": "Grass", "look": {"colour": "green", "tip_colour": "#0a0B0c", "glow_colour": "bright"}})");
  Write(content / "Ember.json", R"({"asset": "packet", "base": "LongGrass", "look": {"glow_colour": "#204060"}})");
  Write(content / "Shine.json", R"({"asset": "packet", "base": "Sand", "look": {"glow": "Test/Bumps", "glow_colour": "#FF0080", "glow_strength": 0.5}})");
  Write(content / "NoPicture.json", R"({"asset": "packet", "base": "Sand", "look": {"colour": "Test/Nowhere"}})");
  Write(content / "UnknownBase.json", R"({"asset": "packet", "base": "Lava"})");
  Write(content / "UnknownKey.json", R"({"asset": "packet", "base": "LongGrass", "look": {"colour": "#FF8000"}, "crunchy": true})");
}

bool Said(std::string_view asset, std::string_view text) {
  return std::ranges::any_of(fabric::Problems(), [&](const fabric::Problem& problem) { return problem.asset == asset && problem.text.contains(text); });
}

// A packet by its path, checked to be there; one with nothing set when it is not, for the checks that follow.
const packets::Packet& PacketNamed(std::string_view path) {
  static const packets::Packet kNone;
  const packets::Packet* const packet = packets::FindPacket(path);
  Check(packet != nullptr, std::format("{} loads as a packet", path));
  return packet != nullptr ? *packet : kNone;
}

void CheckTestMod() {
  const std::span<const packets::Packet> all = packets::Packets();
  Check(all.size() >= 4 && all[0].path == "TiP/Grass" && all[1].path == "TiP/LongGrass" && all[2].path == "TiP/Sand" && all[3].path == "TiP/Snow", "the game's four come first, in their order");
  for (size_t i = 0; i < std::min<size_t>(all.size(), 4); ++i) {
    Check(all[i].surface == 0 && all[i].mod.empty() && all[i].base == Base(i) && all[i].look.IsBases(), all[i].path + " is the game's own");
  }
  std::vector<std::string> order;
  for (const packets::Packet& packet : all) {
    if (packet.mod == "Test") {
      order.push_back(packet.path);
      Check(packets::PacketOfSurface(packet.surface) == &packet, packet.path + " is found by its number");
    }
  }
  Check(order == std::vector<std::string>{"Test/First", "Test/BadColour", "Test/Bare", "Test/Ember", "Test/NoPicture", "Test/Second", "Test/Shine", "Test/UnknownBase", "Test/UnknownKey", "Test/Full"}, "a mod's packets by their order, then by path");
  const packets::Packet& full = PacketNamed("test/FULL");
  Check(full.base == Base::kSnow && full.name == "Full" && full.help == "All of it" && full.icon == "Test/Colour", "a packet's base, name, help and icon, found without case");
  Check(full.look.colour == "Test/Colour" && full.look.normal == "Test/Bumps" && full.look.uvScale == 2.5f, "a packet's look");
  Check(full.soldInShop && full.level == 7 && full.price == 90 && full.order == 3.0f, "a packet's shop fields");
  const packets::Packet& bare = PacketNamed("Test/Bare");
  Check(bare.base == Base::kGrass && bare.look.IsBases() && !bare.soldInShop && bare.level == 0 && bare.price == 0 && bare.icon.empty(), "a packet without a field is the game's grass, for everyone");
  const packets::Packet& second = PacketNamed("Test/Second");
  Check(!second.soldInShop && second.level == 0, "a level without the shop is not read");
  const packets::Packet& bad = PacketNamed("Test/BadColour");
  Check(!bad.look.bladeColour && bad.look.tipColour == 0x0A0B0Cu, "a colour that does not read is the game's own, the other is kept");
  Check(Said("Test/BadColour", "is not \"#RRGGBB\""), "a colour that does not read is said");
  Check(!bad.look.Glows() && Said("Test/BadColour", "so it does not glow"), "nor does a glow colour that does not read glow");
  const packets::Look& shine = PacketNamed("Test/Shine").look;
  Check(shine.Glows() && !shine.IsBases() && shine.glow == "Test/Bumps" && shine.glowColour == 0xFF0080u && shine.glowStrength == 0.5f, "a glow's picture, colour and strength");
  Check(PacketNamed("Test/Ember").look.Glows() && PacketNamed("Test/Ember").look.glowStrength == 1.0f && !full.look.Glows(), "a glow colour is enough to glow, and a look without one does not");
  Check(PacketNamed("Test/NoPicture").base == Base::kSand && Said("Test/NoPicture", "picture cannot be read"), "a packet whose picture is missing loads and says so");
  Check(PacketNamed("Test/UnknownBase").base == Base::kGrass && Said("Test/UnknownBase", "Lava"), "a base that is not known is said, and is grass as a missing one is");
  Check(PacketNamed("Test/UnknownKey").look.bladeColour == 0xFF8000u, "a packet with a key nobody knows loads");
  Check(packets::FindPacket("Test/Nothing") == nullptr && packets::PacketOfSurface(0) == nullptr && packets::PacketOfSurface(60000) == nullptr, "no packet where there is none");
}

// The layer -----------------------------------------------------------------------------------------------------------

constexpr int32_t kAcross = 129;
constexpr int32_t kMiddle = 64;
constexpr packets::VertexBox kWhole{0, 0, kAcross - 1, kAcross - 1};
constexpr float kWidth = 512.0f;

uint32_t VertexAt(int32_t x, int32_t z) {
  return uint32_t(x * kAcross + z);
}

std::unique_ptr<packets::Ground> NewGround() {
  auto ground = std::make_unique<packets::Ground>();
  ground->width = kWidth;
  packets::ForgetLayer(ground.get());
  return ground;
}

// A disc over the grid's middle that reaches a few vertices each way, pouring the bases given.
packets::PourDisc DiscOf(std::array<bool, packets::kBaseCount> bases) {
  return {.x = kWidth * 0.5f, .z = kWidth * 0.5f, .radius = 12.0f, .bases = bases};
}

void SetAround(float* field, float value) {
  for (int32_t x = kMiddle - 1; x <= kMiddle + 1; ++x) {
    for (int32_t z = kMiddle - 1; z <= kMiddle + 1; ++z) {
      field[VertexAt(x, z)] = value;
    }
  }
}

// What a pour of sand does to the fields, told as the brush tells it.
void PourSand(packets::Ground& ground, const packets::Packet& packet) {
  const packets::PourScope pouring(packet);
  const packets::FieldWrite write(&ground, kWhole, DiscOf({false, false, true, false}));
  SetAround(ground.field.sandField, 1.0f);
  SetAround(ground.field.snowField, 0.0f);
}

void CheckLayer() {
  const packets::Packet& first = PacketNamed("Test/First");
  const packets::Packet& second = PacketNamed("Test/Second");
  const packets::Packet& snow = PacketNamed("Test/Full");
  const packets::Packet& sand = PacketNamed("TiP/Sand");
  const uint32_t middle = VertexAt(kMiddle, kMiddle);
  const uint32_t far = VertexAt(10, 10);
  const std::unique_ptr<packets::Ground> ground = NewGround();
  const auto sandAt = [&](uint32_t vertex) { return packets::SurfaceAt(ground.get(), Base::kSand, vertex); };

  PourSand(*ground, sand);
  Check(packets::LayerOf(ground.get()) == nullptr, "the game's own packets need no layer");
  PourSand(*ground, first);
  Check(sandAt(middle) == first.surface, "a packet poured over full sand of the game's takes it");
  Check(sandAt(far) == 0 && packets::SurfaceAt(ground.get(), Base::kSnow, middle) == 0, "only where it was poured, and only its base");
  PourSand(*ground, second);
  Check(sandAt(middle) == second.surface, "another packet over full sand takes it");
  PourSand(*ground, sand);
  Check(sandAt(middle) == 0, "the game's packet over full sand takes it back");

  PourSand(*ground, first);
  {
    const packets::FieldWrite dig(ground.get(), kWhole);
    ground->field.sandField[middle] = 0.4f;
  }
  Check(sandAt(middle) == first.surface, "sand dug lower stays the packet's");
  ground->field.sandField[middle] = 0.0f;
  Check(sandAt(middle) == 0, "sand taken away is nobody's, told or not");
  {
    const packets::FieldWrite brush(ground.get(), kWhole, DiscOf({false, false, true, false}));
    ground->field.sandField[middle] = 0.2f;
  }
  Check(sandAt(middle) == 0 && sandAt(VertexAt(kMiddle + 1, kMiddle)) == 0, "the game's brush makes what it adds and what is full the game's");

  PourSand(*ground, first);
  {
    const packets::PourScope pouring(snow);
    const packets::FieldWrite brush(ground.get(), kWhole, DiscOf({false, false, false, true}));
    ground->field.snowField[middle] = 1.0f;
    ground->field.sandField[middle] = 0.0f;
  }
  Check(sandAt(middle) == 0 && packets::SurfaceAt(ground.get(), Base::kSnow, middle) == snow.surface, "snow over sand is the snow's packet");
  Check(sandAt(VertexAt(kMiddle + 1, kMiddle)) == first.surface, "a snow brush leaves the sand beside it whose it was");

  PourSand(*ground, first);
  ground->field.mudField[middle] = 0.5f;
  PourSand(*ground, second);
  Check(sandAt(middle) == first.surface && sandAt(VertexAt(kMiddle + 1, kMiddle)) == second.surface, "a brush that skips mud leaves its sand whose it was");
  ground->field.mudField[middle] = 0.0f;
  {
    const packets::FieldWrite mould(ground.get(), {kMiddle, kMiddle, kMiddle, kMiddle});
    ground->field.sandField[middle] = 0.0f;
    ground->field.sandField[middle] = 1.0f;
  }
  Check(sandAt(middle) == first.surface, "a mould that leaves the sand as it was leaves whose it is");
  packets::ForgetLayer(ground.get());
  Check(packets::LayerOf(ground.get()) == nullptr && sandAt(middle) == 0, "a ground made again has the game's own");

  // Grass: its ceiling, its water and the edge of the disc.
  const packets::Packet& grass = PacketNamed("Test/BadColour");
  constexpr float kFull = std::bit_cast<float>(0x3F8020C5u);
  std::ranges::fill(ground->field.grassLengthField, kFull);
  ground->field.heightField[VertexAt(kMiddle + 1, kMiddle)] = -3.0f;
  ground->field.driedGroundField[VertexAt(kMiddle, kMiddle + 1)] = 0.5f;
  {
    const packets::PourScope pouring(grass);
    const packets::FieldWrite brush(ground.get(), kWhole, DiscOf({true, false, false, false}));
  }
  const auto grassAt = [&](int32_t x, int32_t z) { return packets::SurfaceAt(ground.get(), Base::kGrass, VertexAt(x, z)); };
  Check(grassAt(kMiddle, kMiddle) == grass.surface && grassAt(10, 10) == 0, "grass over full grass, inside the disc alone");
  Check(grassAt(kMiddle + 1, kMiddle) == 0 && grassAt(kMiddle, kMiddle + 1) == 0, "not under water nor on dried ground");
  packets::ForgetLayer(ground.get());
}

// What a recording takes of a ground: nothing without a mod's packet, else the paths and where they are.
void CheckFingerprint() {
  const packets::Packet& first = PacketNamed("Test/First");
  const packets::Packet& second = PacketNamed("Test/Second");
  const std::unique_ptr<packets::Ground> ground = NewGround();
  const auto print = [&] { return packets::GroundFingerprint(ground.get()); };
  Check(packets::GroundFingerprint(nullptr) == 0 && print() == 0, "a ground without a layer adds nothing to a fingerprint");
  PourSand(*ground, first);
  const uint32_t firsts = print();
  Check(firsts != 0 && print() == firsts, "a mod's ground has a number that stays");
  PourSand(*ground, second);
  const uint32_t seconds = print();
  Check(seconds != 0 && seconds != firsts, "another packet's another number");
  PourSand(*ground, first);
  Check(print() == firsts, "and the first again its own");
  {
    const packets::FieldWrite dig(ground.get(), kWhole);
    ground->field.sandField[VertexAt(kMiddle, kMiddle)] = 0.0f;
  }
  Check(print() != firsts && print() != 0, "ground dug up shows");
  PourSand(*ground, PacketNamed("TiP/Sand"));
  Check(packets::LayerOf(ground.get()) != nullptr && print() == 0, "all of it taken back by the game's adds nothing");

  // Two missing mods' paths, which are numbered as they are first seen: here in one order and there in the other.
  const auto lay = [&](std::string_view paths) {
    packets::RestoreGround(ground.get(), std::format(R"({{"format":1,"Sand":[{{"row":{},"runs":[[{},""],{}]}}]}})", kMiddle, kMiddle - 1, paths));
    return print();
  };
  const uint32_t one = lay(R"([1,"Order/B"],[1,"Order/A"])");
  const uint32_t other = lay(R"([1,"Order/A"],[1,"Order/B"])");
  Check(one != 0 && other != 0 && one != other, "two paths the other way round are another ground");
  Check(packets::SurfaceOfPath("Order/B") < packets::SurfaceOfPath("Order/A") && lay(R"([1,"order/b"],[1,"ORDER/a"])") == one, "a path's letters and number do not matter");
  packets::ForgetLayer(ground.get());
  Check(print() == 0, "a ground made again adds nothing");
}

// A ground saved and brought back: the packets loaded, one whose mod is missing and one that is of another base now.
void CheckSave() {
  const packets::Packet& first = PacketNamed("Test/First");
  const packets::Packet& snow = PacketNamed("Test/Full");
  const std::unique_ptr<packets::Ground> ground = NewGround();
  const auto surfaceAt = [&](Base base, int32_t x, int32_t z) { return packets::SurfaceAt(ground.get(), base, VertexAt(x, z)); };
  Check(packets::SaveGround(ground.get()).empty(), "a ground without a layer saves nothing");
  PourSand(*ground, first);
  const std::string saved = packets::SaveGround(ground.get());
  Check(saved == R"({"Sand":[{"row":63,"runs":[[63,""],[3,"Test/First"],[63,""]]},{"row":64,"runs":[[63,""],[3,"Test/First"],[63,""]]},{"row":65,"runs":[[63,""],[3,"Test/First"],[63,""]]}],"format":1})", "a ground's part is as the old build wrote it: " + saved);
  packets::ForgetLayer(ground.get());
  packets::RestoreGround(ground.get(), saved);
  Check(surfaceAt(Base::kSand, kMiddle, kMiddle) == first.surface && surfaceAt(Base::kSand, kMiddle + 2, kMiddle) == 0, "a restored ground is whose it was");
  Check(packets::SaveGround(ground.get()) == saved, "and saves the same again");

  // Runs to the row's end, a missing mod's packet, one of another base, and a vertex whose sand is gone.
  std::ranges::fill(ground->field.sandField, 1.0f);
  ground->field.sandField[VertexAt(5, 0)] = 0.0f;
  const std::string others = R"({"Sand":[{"row":5,"runs":[[2,"Gone/Glitter"],[7,"Test/Full"],[120,"Test/First"]]}],"format":1})";
  packets::RestoreGround(ground.get(), others);
  const uint16_t missing = surfaceAt(Base::kSand, 5, 1);
  Check(missing != 0 && packets::PacketOfSurface(missing) == nullptr && packets::PathOfSurface(missing) == "Gone/Glitter", "a missing mod's packet keeps its path under a number of its own");
  Check(packets::SurfaceOfPath("gone/glitter") == missing && packets::SurfaceOfPath("Gone/Other") != missing, "one number a path");
  Check(surfaceAt(Base::kSand, 5, 0) == 0 && surfaceAt(Base::kSand, 5, 2) == snow.surface && surfaceAt(Base::kSand, 5, 128) == first.surface, "a run reaches the row's end, and no sand is nobody's");
  Check(packets::SaveGround(ground.get()) == R"({"Sand":[{"row":5,"runs":[[1,""],[1,"Gone/Glitter"],[7,"Test/Full"],[120,"Test/First"]]}],"format":1})", "what cannot be shown is saved as it was");
  const auto surfaces = packets::GroundSurfacesOf(ground.get(), 90001);
  const auto rowAt = [&](int32_t z) { return surfaces != nullptr ? surfaces->ids[size_t(z * kAcross + 5) * 4 + size_t(Base::kSand)] & 127 : -1; };
  Check(rowAt(1) == 0 && rowAt(4) == 0 && rowAt(100) > 0, "and looks like the game's own");

  for (const char* const broken : {"nonsense", "[]", R"({"format":2,"Sand":[]})", R"({"format":1,"Sand":[{"row":900,"runs":[[1,"Test/First"]]},{"row":3,"runs":[[-4,"Test/First"]]},{"row":3,"runs":5},7],"Snow":4})"}) {
    packets::RestoreGround(ground.get(), broken);
    Check(packets::SaveGround(ground.get()).empty(), std::format("a part that is damaged lays nothing: {}", broken));
  }
  packets::RestoreGround(ground.get(), R"({"format":1,"Sand":[{"row":3,"runs":[[4000000000,"Test/First"],[9,"Test/First"]]}]})");
  Check(surfaceAt(Base::kSand, 3, 128) == first.surface && surfaceAt(Base::kSand, 4, 0) == 0, "a run longer than its row ends with it");
  packets::ForgetLayer(ground.get());
}

// The pictures and what is drawn ----------------------------------------------------------------------------------------

void CheckPictures(const fs::path& mods) {
  const fs::path colour = mods / "Test" / "content" / "Colour.png";
  const fs::path bumps = mods / "Test" / "content" / "Bumps.png";
  const uint32_t side = packets::PictureSide({colour, bumps, mods / "Test" / "nothing.png"});
  Check(side == 64, "the pictures' size is the largest one's");
  std::string why;
  const std::optional<terrain::GroundPicture> same = packets::ReadGroundPicture(bumps, side, &why);
  Check(same && same->side == 64 && same->levels.size() == 7, "a picture has every level down to one texel");
  bool kept = same.has_value();
  for (uint32_t texel = 0; kept && texel < 64 * 64; ++texel) {
    const uint8_t* const at = same->levels[0].data() + size_t{texel} * 4;
    kept = at[0] == texel % 64 && at[1] == texel / 64 && at[2] == 100 && at[3] == 255;
  }
  Check(kept, "a picture of the size is kept texel for texel");
  Check(same && same->levels.back().size() == 4 && std::abs(int(same->levels.back()[0]) - 32) <= 1 && same->levels.back()[2] == 100, "the last level is the picture's mean");
  const std::optional<terrain::GroundPicture> grown = packets::ReadGroundPicture(colour, side, &why);
  Check(grown && grown->levels[0].size() == 64 * 64 * 4, "a smaller picture is brought to the size");
  if (grown) {
    // Texel 0 lies a quarter of a source texel past the edge: a quarter of column 31 and three of column 0.
    Check(std::abs(int(grown->levels[0][0]) - 8) <= 1 && grown->levels[0][2] == 200, "and repeats across its edges");
  }
  Check(!packets::ReadGroundPicture(mods / "Test" / "mod.toml", side, &why) && !why.empty(), "a file that is no picture is refused");
}

// The mods' grass colours on a ground: at its own vertices, at the bare ones beside them, and beside the game's grass.
void CheckGrassDrawing(packets::Ground& ground, uint32_t& tick) {
  const packets::Packet& tipped = PacketNamed("Test/BadColour");   // a tip colour alone, 0x0A0B0C
  const packets::Packet& orange = PacketNamed("Test/UnknownKey");  // long grass, 0xFF8000
  const auto pour = [&](const packets::Packet& packet, float* field, float value) {
    const packets::PourScope pouring(packet);
    const packets::FieldWrite write(&ground, kWhole);
    SetAround(field, value);
  };
  ground.field.grassLengthField[VertexAt(kMiddle + 2, kMiddle)] = 1.0f;
  pour(tipped, ground.field.grassLengthField, 1.0f);
  pour(orange, ground.field.longGrassLengthField, 0.5f);
  const auto surfaces = packets::GroundSurfacesOf(&ground, tick++);
  Check(surfaces != nullptr && (surfaces->bases & 3) == 3, "the mods' short and long grass are drawn");
  if (surfaces == nullptr) {
    return;
  }
  using Texel = std::array<int, 4>;
  const auto tint = [&](terrain::GroundSurfaces::Tint map, int32_t x, int32_t z) {
    const uint8_t* const at = surfaces->tints[map].data() + size_t(z * kAcross + x) * 4;
    return Texel{at[0], at[1], at[2], at[3]};
  };
  Check(tint(terrain::GroundSurfaces::kGrassTip, kMiddle, kMiddle) == Texel{0x0A, 0x0B, 0x0C, 255} && tint(terrain::GroundSurfaces::kGrassRoot, kMiddle, kMiddle) == Texel{}, "a tip colour alone leaves the roots the game's");
  Check(tint(terrain::GroundSurfaces::kLongGrass, kMiddle, kMiddle) == Texel{255, 128, 0, 255} && tint(terrain::GroundSurfaces::kLongGrass, kMiddle - 2, kMiddle) == Texel{255, 128, 0, 255}, "long grass has its colour, and the bare vertices beside it too");
  Check(tint(terrain::GroundSurfaces::kGrassTip, kMiddle + 2, kMiddle) == Texel{} && tint(terrain::GroundSurfaces::kGrassTip, kMiddle + 2, kMiddle + 1)[3] == 170, "the game's grass keeps its own, and a bare vertex between them has the mean");
  Check(tint(terrain::GroundSurfaces::kLongGrass, kMiddle - 3, kMiddle) == Texel{}, "and no further");
  Check(surfaces->glowing == 0 && tint(terrain::GroundSurfaces::kLongGrassGlow, kMiddle, kMiddle) == Texel{}, "none of it glows");
  pour(PacketNamed("Test/Ember"), ground.field.longGrassLengthField, 0.6f);
  const auto lit = packets::GroundSurfacesOf(&ground, tick++);
  const uint8_t* const glow = lit->tints[terrain::GroundSurfaces::kLongGrassGlow].data() + size_t(kMiddle * kAcross + kMiddle) * 4;
  Check(lit->glowing == 2 && std::abs(int(glow[0]) - 0x10) <= 1 && std::abs(int(glow[1]) - 0x20) <= 1 && std::abs(int(glow[2]) - 0x30) <= 1, "long grass that glows has its glow over the strongest one");
  Check(lit->tints[terrain::GroundSurfaces::kLongGrass][size_t(kMiddle * kAcross + kMiddle) * 4 + 3] == 0, "and the game's colour, having none of its own");
  SetAround(ground.field.grassLengthField, 0.0f);
  SetAround(ground.field.longGrassLengthField, 0.0f);
}

// A sand that glows: dark while its picture is read, then with it.
void CheckGlowDrawing(packets::Ground& ground, uint32_t& tick) {
  PourSand(ground, PacketNamed("Test/Shine"));
  auto surfaces = packets::GroundSurfacesOf(&ground, tick++);
  const terrain::GroundLook first = surfaces->looks.back();
  Check(surfaces->glowing == 1u << uint32_t(Base::kSand) && first.glow_layer < 0.0f, "a glow waits for its picture");
  Check(std::abs(first.glow[0] - 0.5f) < 0.01f && first.glow[1] == 0.0f && std::abs(first.glow[2] - 0.25f) < 0.01f, "a glow's colour has its strength in it");
  for (int wait = 0; wait < 500 && surfaces->looks.back().glow_layer <= 0.0f; ++wait) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    surfaces = packets::GroundSurfacesOf(&ground, tick++);
  }
  Check(surfaces->looks.back().glow_layer > 0.0f, "and has it once it is read");
}

// The ground that glows as what lights from it takes it: a quad a cell, as bright as the cell shows of the glow.
void CheckEmitters() {
  constexpr float kDecode[4] = {72.0f, 31.0f, 255.0f, 1.0f / 512.0f};
  constexpr uint8_t kLevel = 110;  // about 0 in the world
  const auto fields = std::make_unique<terrain::FieldImages>();
  const auto surfaces = std::make_unique<terrain::GroundSurfaces>();
  for (size_t vertex = 0; vertex < terrain::FieldImages::kTexels; ++vertex) {
    fields->a[vertex * 4] = kLevel;
  }
  const auto emitters = [&] { return terrain::GroundEmittersOf(*fields, *surfaces, kDecode, 512.0f); };
  const auto brightest = [&] {
    float most = 0.0f;
    for (const terrain::GroundEmitter& emitter : emitters()) {
      most = std::max({most, emitter.scale[0], emitter.scale[1], emitter.scale[2]});
    }
    return most;
  };
  const size_t middle = size_t(kMiddle * kAcross + kMiddle) * 4;
  surfaces->looks = {{}, {.uv_scale = 2.0f, .glow_layer = 3.0f, .glow = {1.0f, 0.0f, 0.5f}}, {.glow = {0.0f, 1.0f, 0.0f}}};
  surfaces->ids[middle + 2] = 1;
  fields->b[middle] = 255;
  Check(emitters().empty(), "ground of which nothing glows gives no light");
  surfaces->glowing = 1u << uint32_t(Base::kSand);
  const std::vector<terrain::GroundEmitter> lit = emitters();
  Check(lit.size() == 4 && std::ranges::all_of(lit, [](const auto& emitter) { return emitter.picture == 3 && emitter.scale[0] == 0.25f && emitter.scale[1] == 0.0f && emitter.scale[2] == 0.125f; }), "one vertex of glowing sand lights the four cells round it with its picture, a quarter each");
  if (lit.empty()) {
    return;
  }
  // The last of the four lies from the middle of the garden on: its second corner is the vertex itself.
  const terrain::GroundEmitter& last = lit.back();
  Check(last.corners[1][0] == 0.0f && last.corners[1][2] == 0.0f && last.corners[3][0] == 4.0f && last.corners[3][2] == 4.0f && std::abs(last.corners[1][1] - 2.0f) < 0.2f, "a quad lies over its cell");
  Check(last.uvs[1][0] == 4.0f && last.uvs[1][1] == 4.0f && last.uvs[3][0] == 4.0625f, "and has the picture as the ground shows it");
  const size_t beside = middle + 4;
  fields->a[beside] = kLevel + 20;
  const std::vector<terrain::GroundEmitter> tilted = emitters();
  const std::vector<float> ground = terrain::GroundPositions(*fields, kDecode, 512.0f);
  Check(tilted.size() == 4 && std::ranges::all_of(tilted, [&](const auto& emitter) { return std::ranges::all_of(emitter.corners, [&](const auto& corner) { return std::abs(corner[1] - 2.0f - ground[(size_t(corner[2] / 4.0f + 64.0f) * kAcross + size_t(corner[0] / 4.0f + 64.0f)) * 3 + 1]) < 0.001f; }); }), "on a slope every corner is as far over the ground");
  Check(tilted.back().corners[0][1] - tilted.back().corners[1][1] > 1.0f, "so the quad leans with it");
  fields->a[beside] = kLevel;

  surfaces->looks[1].glow_layer = -1.0f;
  Check(emitters().empty(), "a picture that is not read yet gives nothing");
  surfaces->ids[middle + 2] = 2 | terrain::GroundSurfaces::kSharedByCell;
  const std::vector<terrain::GroundEmitter> plain = emitters();
  Check(plain.size() == 4 && plain[0].picture == 0 && plain[0].scale[1] == 0.25f, "a glow without a picture lights in its colour");
  fields->b[middle + 1] = 255;
  Check(emitters().empty(), "snow over it hides it");
  fields->b[middle + 1] = 0;
  fields->a[middle + 2] = 255;
  Check(emitters().empty(), "so does grass");
  surfaces->tints[terrain::GroundSurfaces::kGrassGlow][middle] = 255;
  Check(emitters().size() == 4 && brightest() == 0.5f, "and grass that glows lights in its own colour");
  surfaces->tints[terrain::GroundSurfaces::kLongGrassGlow][middle + 2] = 255;
  const std::vector<terrain::GroundEmitter> grown = emitters();
  Check(grown.size() == 8 && grown[0].scale[2] == 0.0f && grown[1].scale[0] == 0.0f && grown[1].scale[2] > 0.0f && grown[1].corners[0][1] > grown[0].corners[0][1], "long grass has a quad of its own, higher up");
  surfaces->tints[terrain::GroundSurfaces::kLongGrassGlow][middle + 2] = 0;
  fields->a[middle + 1] = 255;
  Check(emitters().empty(), "dried ground gives nothing");
  fields->a[middle + 1] = 0;
  fields->a[middle] = 0;
  Check(std::abs(brightest() - 0.15f) < 0.001f, "and under water the most of it is lost");
}

void CheckDrawing() {
  const packets::Packet& first = PacketNamed("Test/First");
  const packets::Packet& second = PacketNamed("Test/Second");
  const std::unique_ptr<packets::Ground> ground = NewGround();
  uint32_t tick = 1;
  Check(packets::GroundSurfacesOf(ground.get(), tick++) == nullptr, "a ground without a layer is drawn as the game draws it");
  PourSand(*ground, first);
  auto surfaces = packets::GroundSurfacesOf(ground.get(), tick++);
  Check(surfaces != nullptr && surfaces->bases == 1u << uint32_t(Base::kSand), "a packet's sand is drawn, and no other base");
  if (surfaces == nullptr) {
    return;
  }
  const auto entry = [&](int32_t x, int32_t z) { return surfaces->ids[size_t(z * kAcross + x) * 4 + size_t(Base::kSand)]; };
  const uint8_t row = entry(kMiddle, kMiddle) & 127;
  Check(row != 0 && entry(kMiddle, kMiddle) == (row | 128) && entry(kMiddle - 3, kMiddle) == (row | 128), "one ground alone is shared by every cell that reaches it");
  Check(entry(kMiddle + 3, kMiddle) == 128 && entry(kMiddle - 4, kMiddle) == 128, "and by no other");

  // The picture is read on a thread of its own: the look names it once it is there.
  for (int wait = 0; wait < 500 && surfaces->looks[row].colour_layer == 0.0f; ++wait) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    surfaces = packets::GroundSurfacesOf(ground.get(), tick++);
  }
  const uint32_t layer = uint32_t(surfaces->looks[row].colour_layer);
  Check(layer != 0 && surfaces->pictures[layer - 1] != nullptr && surfaces->looks[row].normal_layer == 0.0f && surfaces->looks[row].uv_scale == 1.0f, "a look names its picture once it is read, and none it does not have");
  Check(packets::GroundSurfacesOf(ground.get(), tick) == packets::GroundSurfacesOf(ground.get(), tick + 1), "nothing is made again while nothing changes");
  tick += 2;

  // Two packets side by side: the cells between them mix.
  {
    const packets::PourScope pouring(second);
    const packets::FieldWrite write(ground.get(), kWhole);
    ground->field.sandField[VertexAt(kMiddle + 2, kMiddle)] = 0.5f;
  }
  surfaces = packets::GroundSurfacesOf(ground.get(), tick++);
  const uint8_t other = entry(kMiddle + 2, kMiddle);
  Check(entry(kMiddle, kMiddle) == row && (other & 127) != 0 && (other & 127) != row && other < 128, "cells that reach two grounds are not shared");
  Check(entry(kMiddle + 3, kMiddle) == ((other & 127) | 128) && entry(kMiddle - 2, kMiddle) == (row | 128), "cells that reach one are");
  // Both packets have a row by now. A garden left gives them back, and only what still lies there takes one again.
  ground->field.sandField[VertexAt(kMiddle + 2, kMiddle)] = 0.0f;
  const uint64_t before = surfaces->looks_serial;
  packets::ForgetGroundLooks();
  surfaces = packets::GroundSurfacesOf(ground.get(), tick++);
  Check(surfaces != nullptr && surfaces->looks_serial > before && surfaces->looks.size() == 2 && (surfaces->ids[size_t(kMiddle * kAcross + kMiddle) * 4 + size_t(Base::kSand)] & 127) != 0, "a garden left gives its looks back, and what lies there is given one anew");
  CheckGrassDrawing(*ground, tick);
  CheckGlowDrawing(*ground, tick);
  SetAround(ground->field.sandField, 0.0f);
  Check(packets::GroundSurfacesOf(ground.get(), tick++) == nullptr, "a ground whose packets are all gone is the game's again");
  packets::ForgetLayer(ground.get());
}

// The old build's packets, as their files say -----------------------------------------------------------------------------

struct OldPacket {
  const char* path;
  const char* name;
  Base base;
  const char* icon = "";
  packets::Look look{};
  bool sold = false;
  int32_t level = 0;
  int32_t price = 0;
};

const std::vector<OldPacket>& OldPackets() {
  static const std::vector<OldPacket> old = {
      {"ModelProbe/AquaSnow", "Aqua Snow", Base::kSnow, "ModelProbe/IconAquaSnow"},
      {"ModelProbe/BlueGrass", "Blue Grass", Base::kGrass, "", {.bladeColour = 0x1C3FC8, .tipColour = 0x3C74F0}},
      {"ModelProbe/CoralSand", "Coral Sand", Base::kSand},
      {"ModelProbe/DuskLongGrass", "Dusk Long Grass", Base::kLongGrass, "", {.bladeColour = 0xC86432}},
      {"ModelProbe/GoldSand", "Gold Sand", Base::kSand, "ModelProbe/IconGoldSand"},
      {"ModelProbe/LateSnow", "Late Snow", Base::kSnow, "", {}, true, 30, 100},
      {"ModelProbe/MintGrass", "Mint Grass", Base::kGrass, "ModelProbe/IconMintGrass", {.bladeColour = 0x3CC8A0, .tipColour = 0xA0F0D0}},
      {"ModelProbe/PrizeSand", "Prize Sand", Base::kSand, "", {}, true, 1, 250},
      {"ModelProbe/PrizeSnow", "Prize Snow", Base::kSnow, "ModelProbe/IconPrizeSnow", {}, true, 3, 500},
      {"ModelProbe/PurpleLongGrass", "Purple Long Grass", Base::kLongGrass, "", {.bladeColour = 0x8A2BD0}},
      {"ModelProbe/RedSand", "Red Sand", Base::kSand, "", {.colour = "ModelProbe/RedSandGround"}},
      {"MenuSigns/Ass", "Ass", Base::kGrass, "MenuSigns/pregrex", {.bladeColour = 0x00FF00}},
  };
  return old;
}

void CheckOldPackets() {
  for (const OldPacket& old : OldPackets()) {
    const packets::Packet& packet = PacketNamed(old.path);
    Check(packet.name == old.name && packet.base == old.base && packet.icon == old.icon, std::string(old.path) + ": its name, base and icon");
    Check(packet.look.colour == old.look.colour && packet.look.normal.empty() && packet.look.uvScale == 1.0f && packet.look.bladeColour == old.look.bladeColour && packet.look.tipColour == old.look.tipColour, std::string(old.path) + ": its look");
    Check(packet.soldInShop == old.sold && packet.level == old.level && packet.price == old.price, std::string(old.path) + ": how it is sold");
    Check(packet.surface != 0, std::string(old.path) + ": it has a number");
    Check(std::ranges::none_of(fabric::Problems(), [&](const fabric::Problem& problem) { return problem.asset == old.path; }), std::string(old.path) + ": nothing is wrong with it");
  }
  const size_t loaded = size_t(std::ranges::count_if(packets::Packets(), [](const packets::Packet& packet) { return packet.mod == "ModelProbe" || packet.mod == "MenuSigns"; }));
  Check(loaded == OldPackets().size(), std::format("the old mods have twelve packets ({} loaded)", loaded));
  std::printf("packets: the old build's %zu packets read\n", loaded);
}

void CheckOwning() {
  const auto shop = std::ranges::find_if(packets::Packets(), [](const packets::Packet& packet) { return packet.soldInShop; });
  Check(shop != packets::Packets().end(), "one of the packets is sold in the shop");
  if (shop == packets::Packets().end()) {
    return;
  }
  Check(!packets::IsOwned(*shop) && packets::SaveOwned().empty(), "a packet of the shop is not the player's before it is bought");
  Check(packets::IsOwned(PacketNamed("Test/First")), "a packet that is not sold is");
  packets::Own(*shop);
  packets::Own(PacketNamed("Test/First"));
  const std::string save = packets::SaveOwned();
  Check(save == std::format(R"({{"format":1,"owned":["{}"]}})", shop->path), std::format("the save names what was bought alone: {}", save));
  packets::RestoreOwned("");
  Check(!packets::IsOwned(*shop), "a garden without any forgets them");
  packets::RestoreOwned(std::format(R"({{"format":1,"owned":["Gone/Glitter","{}"]}})", shop->path));
  Check(packets::IsOwned(*shop) && packets::SaveOwned().find("Gone/Glitter") != std::string::npos, "a missing mod's stays in the save");
  for (const char* const damaged : {"{", "[]", R"({"format":2,"owned":["Test/First"]})", R"({"format":1})"}) {
    packets::RestoreOwned(damaged);
    Check(packets::SaveOwned().empty(), std::format("a damaged part gives nothing: {}", damaged));
  }
}

void CheckRing() {
  const std::vector<packets::Packet> many(23);
  std::vector<const packets::Packet*> all;
  for (const packets::Packet& packet : many) {
    all.push_back(&packet);
  }
  const std::array<bool, packets::kRingLeaves> taken = {false, true, false, true, true, false, true, false};
  for (size_t count = 0; count <= all.size(); ++count) {
    const std::span<const packets::Packet* const> owned = std::span(all).first(count);
    std::vector<const packets::Packet*> shown;
    uint32_t page = 0;
    for (bool last = false; !last && page < 10; ++page) {
      const packets::RingPage ring = packets::LayOutRing(owned, taken, page);
      Check(ring.showsGames == (page == 0), std::format("{} packets, page {}: the game's own are on the first page alone", count, page));
      for (uint32_t leaf = 0; leaf < packets::kRingLeaves; ++leaf) {
        if (ring.packets[leaf] == nullptr) {
          continue;
        }
        shown.push_back(ring.packets[leaf]);
        Check(!(ring.showsGames && taken[leaf]) && ring.moreLeaf != leaf, std::format("{} packets, page {}: leaf {} is free for one", count, page, leaf));
      }
      last = !ring.moreLeaf || shown.size() == count;
    }
    std::ranges::sort(shown);
    Check(std::ranges::equal(shown, owned), std::format("{} packets: each is on one leaf of one page ({} are)", count, shown.size()));
    if (count > 4) {
      Check(packets::LayOutRing(owned, taken, page).showsGames, std::format("{} packets: the last page opens the first again", count));
    } else {
      Check(!packets::LayOutRing(owned, taken, 0).moreLeaf, std::format("{} packets need one page", count));
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  const fs::path mods = fs::temp_directory_path() / "detip_packets_check";
  fs::remove_all(mods);
  WriteTestMod(mods);
  const bool old = argc > 1 && fs::is_directory(fs::path(argv[1]) / "ModelProbe");
  if (old) {
    for (const char* const name : {"ModelProbe", "MenuSigns"}) {
      fs::copy(fs::path(argv[1]) / name, mods / name, fs::copy_options::recursive);
    }
  }
  fabric::SetReportSink([](const fabric::Problem& problem) { std::printf("%s\n", fabric::Describe(problem).c_str()); });
  packets::Declare();
  Check(packets::Packets().size() == 4, "without mods the game's four packets are there");
  Check(fabric::Start({.mods_dir = mods, .game_version = {}}), "the mods load");
  packets::ReadPackets();
  CheckTestMod();
  CheckLayer();
  CheckFingerprint();
  CheckSave();
  CheckOwning();
  CheckRing();
  CheckPictures(mods);
  CheckDrawing();
  CheckEmitters();
  if (old) {
    CheckOldPackets();
  }
  fabric::Stop();
  std::error_code ignored;
  fs::remove_all(mods, ignored);
  std::printf(gFailures == 0 ? "packets: everything holds\n" : "packets: %d checks failed\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
