#include "game/modding/packets/packets.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <deque>
#include <format>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "fabric/content/content.h"
#include "fabric/game_api.h"

namespace detip::native::modding::packets {

namespace {

using fabric::content::AssetFieldDecl;
using fabric::content::DeclareStruct;
using fabric::content::GameAsset;
using fabric::content::PropertyDecl;
using fabric::content::PropertyType;
using Lines = std::vector<std::string>;

constexpr std::string_view kPacketType = "TiP/Packet";
constexpr std::string_view kTexture = "Texture";
// The names of Base's values, as the files say them.
constexpr std::array<const char*, kBaseCount> kBaseNames = {"Grass", "LongGrass", "Sand", "Snow"};

std::vector<Packet> gPackets;
// The paths that have a number and no packet, numbered on from the packets' last. A deque, as PathOfSurface gives views.
std::deque<std::string> gMissing;

// Reading. GameAsset::json holds every field shown for the packet, each fitted to its type; an empty asset is null.

std::string TextOf(const nlohmann::json& json, const char* key) {
  const auto found = json.find(key);
  return found != json.end() && found->is_string() ? found->get<std::string>() : std::string();
}

template <typename T>
T NumberOf(const nlohmann::json& json, const char* key, T otherwise) {
  const auto found = json.find(key);
  return found != json.end() && found->is_number() ? found->get<T>() : otherwise;
}

nlohmann::json ObjectOf(std::string_view text) {
  nlohmann::json json = nlohmann::json::parse(text, nullptr, false);
  return json.is_object() ? json : nlohmann::json::object();
}

// "#RRGGBB" as 0xRRGGBB; none for any other text.
std::optional<uint32_t> ColourOf(std::string_view text) {
  constexpr size_t kDigits = 6;
  if (text.size() != kDigits + 1 || text.front() != '#') {
    return std::nullopt;
  }
  uint32_t colour = 0;
  const auto [end, error] = std::from_chars(text.data() + 1, text.data() + text.size(), colour, 16);
  return error == std::errc() && end == text.data() + text.size() ? std::optional(colour) : std::nullopt;
}

Base BaseOf(std::string_view name) {
  const auto found = std::ranges::find(kBaseNames, name);
  return found != kBaseNames.end() ? static_cast<Base>(found - kBaseNames.begin()) : Base::kGrass;
}

bool IsGrass(Base base) {
  return base == Base::kGrass || base == Base::kLongGrass;
}

Look ReadLook(Base base, const nlohmann::json& packet) {
  const auto found = packet.find("look");
  if (found == packet.end() || !found->is_object()) {
    return {};
  }
  Look look;
  look.glowColour = ColourOf(TextOf(*found, "glow_colour"));
  look.glowStrength = NumberOf(*found, "glow_strength", 1.0f);
  if (IsGrass(base)) {
    look.bladeColour = ColourOf(TextOf(*found, "colour"));
    look.tipColour = ColourOf(TextOf(*found, "tip_colour"));
    return look;
  }
  look.colour = TextOf(*found, "colour");
  look.normal = TextOf(*found, "normal");
  look.glow = TextOf(*found, "glow");
  look.uvScale = NumberOf(*found, "uv_scale", 1.0f);
  return look;
}

Packet ReadPacket(const GameAsset& asset) {
  const nlohmann::json json = ObjectOf(asset.json);
  Packet packet;
  packet.path = asset.path;
  packet.mod = asset.mod;
  packet.name = TextOf(json, "name");
  packet.help = TextOf(json, "help");
  packet.icon = TextOf(json, "icon");
  packet.base = BaseOf(TextOf(json, "base"));
  packet.look = ReadLook(packet.base, json);
  packet.soldInShop = TextOf(json, "unlock") == "Shop";
  packet.level = NumberOf(json, "level", 0);
  packet.price = NumberOf(json, "price", 0);
  packet.order = NumberOf(json, "order", 0.0f);
  return packet;
}

bool SameText(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// The first number after the packets': the originals have none of their own.
uint16_t FirstMissing() {
  return static_cast<uint16_t>(Packets().size() - kBaseCount + 1);
}

// Declaring.

// What shows for a part of a look that cannot be read.
constexpr std::string_view kGamesOwn = "the game's own shows";
constexpr std::string_view kNoGlow = "it does not glow with it";

// What is doubtful about a packet that loads all the same: that part of it shows its base's look.
Lines WarnPacket(const std::string& text) {
  const nlohmann::json json = ObjectOf(text);
  const Base base = BaseOf(TextOf(json, "base"));
  const nlohmann::json look = json.value("look", nlohmann::json::object());
  Lines warnings;
  const auto warnColour = [&](const char* field, std::string_view without) {
    const std::string colour = TextOf(look, field);
    if (!colour.empty() && !ColourOf(colour)) {
      warnings.push_back(std::format("its look's {} \"{}\" is not \"#RRGGBB\", so {}", field, colour, without));
    }
  };
  const auto warnPicture = [&](const char* field, std::string_view without) {
    const std::string picture = TextOf(look, field);
    std::string why;
    if (!picture.empty() && !fabric::content::TexturePictureOf(picture, &why)) {
      warnings.push_back(std::format("its look's {} picture cannot be read, so {}: {}", field, without, why));
    }
  };
  if (IsGrass(base)) {
    warnColour("colour", kGamesOwn);
    warnColour("tip_colour", kGamesOwn);
  } else {
    warnPicture("colour", kGamesOwn);
    warnPicture("normal", kGamesOwn);
    warnPicture("glow", kNoGlow);
  }
  warnColour("glow_colour", kNoGlow);
  if (!IsGrass(base) && NumberOf(look, "uv_scale", 1.0f) <= 0.0f) {
    warnings.push_back("its look's uv_scale is not above 0, so its pictures repeat as often as the game's");
  }
  return warnings;
}

PropertyDecl Picture(std::string name, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kAsset, .of = std::string(kTexture)}, .help = std::move(help)};
}

PropertyDecl Colour(std::string name, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kString}, .value = std::string(), .help = std::move(help)};
}

PropertyDecl GlowColour(std::string help) {
  return Colour("glow_colour", std::move(help));
}

PropertyDecl GlowStrength() {
  return {.name = "glow_strength", .type = {.type = PropertyType::kFloat}, .value = 1.0, .help = "How strongly it glows, 0 not at all and 2 the most"};
}

AssetFieldDecl LookOf(std::string look, std::vector<std::string> bases) {
  return {.name = "look", .type = {.type = PropertyType::kStruct, .of = std::move(look)}, .label = "Look", .help = "How its ground looks where it lies: its own in place of its base's", .when_field = "base", .when_values = std::move(bases)};
}

AssetFieldDecl ShopOnly(std::string name, std::string label, std::string help) {
  return {.name = std::move(name), .type = {.type = PropertyType::kInt}, .value = int64_t{0}, .label = std::move(label), .help = std::move(help), .when_field = "unlock", .when_values = {"Shop"}};
}

void DeclareEnums() {
  fabric::Namespace tip("tip");
  std::vector<std::pair<std::string, int64_t>> bases;
  for (size_t base = 0; base < kBaseNames.size(); ++base) {
    bases.emplace_back(kBaseNames[base], static_cast<int64_t>(base));
  }
  tip.Enum("PacketBase", std::move(bases));
  tip.Enum("PacketUnlock", {{"Default", 0}, {"Shop", 1}});
}

void DeclareLooks() {
  DeclareStruct({
      .path = "TiP/GroundLook",
      .help = "How a sand or snow packet's ground looks where it lies: its own ground texture in place of the game's sand or snow",
      .fields = {
          Picture("colour", "The ground's colour picture; none for the game's own"),
          Picture("normal", "The ground's normal map; none for the game's own"),
          {.name = "uv_scale", .type = {.type = PropertyType::kFloat}, .value = 1.0, .help = "How many times the picture repeats against the game's own, 1 for as often"},
          Picture("glow", "A picture of what the ground gives out of its own, black where nothing glows; none for the glow colour alone"),
          GlowColour("The colour it glows in, \"#RRGGBB\": the glow picture's light takes it, or without that picture the light grains of the ground glow in it; empty for the picture's own"),
          GlowStrength(),
      },
  });

  DeclareStruct({
      .path = "TiP/GrassLook",
      .help = "How a short grass packet's grass looks where it grows: its colours in place of the game's green, keeping the light and dark of the game's grass",
      .fields = {
          Colour("colour", "The grass's colour, \"#RRGGBB\": the grass takes it on average, with the light and dark of the game's grass about it; empty for the game's own"),
          Colour("tip_colour", "The colour the blades reach at their tips, \"#RRGGBB\" the same way; empty for the colour above all the way up"),
          GlowColour("The colour the blades glow in toward their tips, \"#RRGGBB\"; empty for no glow"),
          GlowStrength(),
      },
  });

  DeclareStruct({
      .path = "TiP/LongGrassLook",
      .help = "How a long grass packet's grass looks where it grows: its colour in place of the game's green, keeping the light and dark of the game's grass",
      .fields = {
          Colour("colour", "The long grass's colour, \"#RRGGBB\": the grass takes it on average, with the light and dark of the game's grass about it; empty for the game's own"),
          GlowColour("The colour the blades glow in toward their tips, \"#RRGGBB\"; empty for no glow"),
          GlowStrength(),
      },
  });
}

}  // namespace

void Declare() {
  DeclareEnums();
  DeclareLooks();
  fabric::content::DeclareAssetType({
      .path = std::string(kPacketType),
      .kind = "packet",
      .label = "Packet",
      .help = "A kind of ground a player buys and pours: a variant of one of the game's own packets, its base, that pours, grows and counts as its base does, and looks and sells as it says",
      .fields = {
          {.name = "base", .type = {.type = PropertyType::kEnum, .of = "tip.PacketBase"}, .label = "Pours as", .help = "The game's packet it's a variant of: it pours, grows and counts as that one does"},
          {.name = "name", .type = {.type = PropertyType::kText}, .value = std::string(), .label = "Name", .help = "Shown where it's picked and sold"},
          {.name = "help", .type = {.type = PropertyType::kText}, .value = std::string(), .label = "Help", .help = "What the shop says of it"},
          {.name = "icon", .type = {.type = PropertyType::kAsset, .of = std::string(kTexture)}, .label = "Icon", .help = "The picture on its star menu leaf and its shop reel; none for its base's"},
          LookOf("TiP/GrassLook", {"Grass"}),
          LookOf("TiP/LongGrassLook", {"LongGrass"}),
          LookOf("TiP/GroundLook", {"Sand", "Snow"}),
          {.name = "unlock", .type = {.type = PropertyType::kEnum, .of = "tip.PacketUnlock"}, .value = std::string("Default"), .label = "Unlock", .help = "Default: every player has it from the start. Shop: bought in the shop, from its level, for its price"},
          ShopOnly("level", "Shop level", "The shop level it's sold from"),
          ShopOnly("price", "Price", "What it costs in the shop"),
          {.name = "order", .type = {.type = PropertyType::kFloat}, .value = 0.0, .label = "Order", .help = "Where it sorts among its mod's packets, lower first; equal ones by path"},
      },
      .warn = WarnPacket,
      .built_in = {
          {.path = "TiP/Grass", .json = R"({"base": "Grass", "name": "Grass"})"},
          {.path = "TiP/LongGrass", .json = R"({"base": "LongGrass", "name": "Long Grass"})"},
          {.path = "TiP/Sand", .json = R"({"base": "Sand", "name": "Sand"})"},
          {.path = "TiP/Snow", .json = R"({"base": "Snow", "name": "Snow"})"},
      },
  });
}

void ReadPackets() {
  std::vector<Packet> packets;
  for (const GameAsset& asset : fabric::content::GameAssets(kPacketType)) {
    packets.push_back(ReadPacket(asset));
  }
  // The assets come by mod already, and by path within one.
  for (auto from = packets.begin(); from != packets.end();) {
    const auto to = std::find_if(from, packets.end(), [&](const Packet& packet) { return packet.mod != from->mod; });
    std::stable_sort(from, to, [](const Packet& a, const Packet& b) { return a.order < b.order; });
    from = to;
  }
  uint16_t next = 1;
  for (Packet& packet : packets) {
    packet.surface = packet.mod.empty() ? 0 : next++;
  }
  gPackets = std::move(packets);
  gMissing.clear();
}

std::span<const Packet> Packets() {
  // Without mods the features' assets are not read, and the game's own packets are all there are.
  if (gPackets.empty()) {
    ReadPackets();
  }
  return gPackets;
}

const Packet* FindPacket(std::string_view path) {
  const std::span<const Packet> packets = Packets();
  const auto found = std::ranges::find_if(packets, [path](const Packet& packet) { return SameText(packet.path, path); });
  return found != packets.end() ? &*found : nullptr;
}

const Packet* PacketOfSurface(uint16_t surface) {
  if (surface == 0) {
    return nullptr;
  }
  const std::span<const Packet> packets = Packets();
  const auto found = std::ranges::find(packets, surface, &Packet::surface);
  return found != packets.end() ? &*found : nullptr;
}

uint16_t SurfaceOfPath(std::string_view path) {
  if (const Packet* const packet = FindPacket(path)) {
    return packet->surface;
  }
  const auto found = std::ranges::find_if(gMissing, [path](const std::string& missing) { return SameText(missing, path); });
  const auto place = static_cast<uint16_t>(found - gMissing.begin());
  if (found == gMissing.end()) {
    gMissing.emplace_back(path);
  }
  return static_cast<uint16_t>(FirstMissing() + place);
}

std::string_view PathOfSurface(uint16_t surface) {
  if (const Packet* const packet = PacketOfSurface(surface)) {
    return packet->path;
  }
  const uint16_t first = FirstMissing();
  return surface >= first && surface < first + gMissing.size() ? std::string_view(gMissing[surface - first]) : std::string_view();
}

std::string_view NameOf(Base base) {
  return kBaseNames[static_cast<size_t>(base)];
}

}  // namespace detip::native::modding::packets
