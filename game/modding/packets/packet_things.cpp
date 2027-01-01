#include "game/modding/packets/packet_things.h"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "game/modding/things/shop_rows.h"
#include "game/modding/things/thing_asset.h"
#include "game/modding/things/thing_class.h"
#include "game/modding/things/thing_maker.h"
#include "platform/platform_log.h"

namespace detip::native::modding::packets {

namespace {

constexpr int32_t kClassPacket = 23;
constexpr int32_t kFirstPacketTag = 951;  // Packet_grass, and the rest in the order of Base

// A packet that is sold, with the key of its tag and, once the registry has it, the tag.
struct Sold {
  const Packet* packet = nullptr;
  std::string key;
  int32_t tag = tags::kNoTag;
};

std::vector<Sold> gSold;

// The name of a packet's tag: the part of its path after the mod's name, its letters and digits, as much of its end as a
// tag's name can have.
std::string TagNameOf(const Packet& packet) {
  const std::string_view path = std::string_view(packet.path).substr(packet.path.find('/') + 1);
  std::string name;
  std::ranges::copy_if(path, std::back_inserter(name), [](unsigned char c) { return std::isalnum(c) != 0; });
  if (name.size() > things::kLongestName) {
    name.erase(0, name.size() - things::kLongestName);
  }
  return things::ClassOf(kClassPacket).tagPrefix + name;
}

things::Thing ThingOf(const Packet& packet) {
  things::Thing thing;
  thing.path = packet.path;
  thing.mod = packet.mod;
  thing.tag = TagNameOf(packet);
  thing.tagClass = kClassPacket;
  thing.base = kFirstPacketTag + static_cast<int32_t>(packet.base);
  if (!packet.name.empty()) {
    thing.texts["name"] = packet.name;
  }
  if (!packet.help.empty()) {
    thing.texts["info"] = packet.help;
  }
  thing.icon = packet.icon;
  thing.price = packet.price;
  return thing;
}

class Maker : public things::ThingMaker {
 public:
  using ThingMaker::ThingMaker;

  bool Make() {
    if (!StartRecord()) {
      return false;
    }
    MakeTexts();
    return MakeStats();
  }
};

}  // namespace

void AddTags(std::vector<tags::ModTag>& tags) {
  ReadPackets();
  gSold.clear();
  for (const Packet& packet : Packets()) {
    if (packet.mod.empty() || !packet.soldInShop) {
      continue;
    }
    if (std::optional<tags::ModTag> tag = things::TagFor(ThingOf(packet))) {
      gSold.push_back({.packet = &packet, .key = tag->key});
      tags.push_back(std::move(*tag));
    }
  }
}

void MakeThings() {
  for (Sold& sold : gSold) {
    const int32_t tag = tags::Find(sold.key);
    if (tag == tags::kNoTag || !Maker(ThingOf(*sold.packet), tag).Make()) {
      continue;
    }
    sold.tag = tag;
    things::AddShopRow({.tag = tag, .level = sold.packet->level});
    platform::LogInfo("packets: {} is sold from level {} as {} (tag {})", sold.packet->path, sold.packet->level, sold.key, tag);
  }
}

const Packet* PacketOfTag(int32_t tag) {
  if (tag < tags::kFirstModTag) {
    return nullptr;
  }
  const auto found = std::ranges::find(gSold, tag, &Sold::tag);
  return found != gSold.end() ? found->packet : nullptr;
}

}  // namespace detip::native::modding::packets
