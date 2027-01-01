#include "game/modding/packets/packet_owning.h"

#include <algorithm>
#include <set>

#include <nlohmann/json.hpp>

#include "platform/platform_log.h"

namespace detip::native::modding::packets {

namespace {

constexpr int kFormat = 1;

// The paths of the packets bought in the garden, those of missing mods with them.
std::set<std::string, std::less<>> gBought;

}  // namespace

bool IsOwned(const Packet& packet) {
  return !packet.soldInShop || gBought.contains(packet.path);
}

void Own(const Packet& packet) {
  if (packet.soldInShop) {
    gBought.insert(packet.path);
  }
}

std::vector<const Packet*> OwnedPackets() {
  std::vector<const Packet*> owned;
  for (const Packet& packet : Packets()) {
    if (!packet.mod.empty() && IsOwned(packet)) {
      owned.push_back(&packet);
    }
  }
  return owned;
}

std::string SaveOwned() {
  return gBought.empty() ? std::string() : nlohmann::json{{"format", kFormat}, {"owned", gBought}}.dump();
}

void RestoreOwned(std::string_view text) {
  gBought.clear();
  if (text.empty()) {
    return;
  }
  const nlohmann::json save = nlohmann::json::parse(text, nullptr, false);
  const bool readable = save.is_object() && save.value("format", nlohmann::json()) == kFormat && save.contains("owned") && save["owned"].is_array();
  if (!readable) {
    platform::LogWarn("packets: what the garden's save says of the packets bought in it cannot be read, so none are the player's");
    return;
  }
  for (const nlohmann::json& path : save["owned"]) {
    if (path.is_string()) {
      gBought.insert(path.get<std::string>());
    }
  }
  platform::LogInfo("packets: the garden has {} of the shop's packets", gBought.size());
}

}  // namespace detip::native::modding::packets
