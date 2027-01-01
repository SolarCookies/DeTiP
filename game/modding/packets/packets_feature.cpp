#include "game/modding/packets/packets_feature.h"

#include <string>
#include <string_view>

#include "fabric/content/content.h"
#include "fabric/report.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/packets/ground_drawing.h"
#include "game/modding/packets/ground_save.h"
#include "game/modding/packets/packet_choice.h"
#include "game/modding/packets/packet_owning.h"
#include "game/modding/packets/packet_things.h"
#include "game/modding/packets/packets.h"
#include "platform/platform_log.h"

namespace detip::native::modding::packets {

namespace {

// The ground of the garden being played; null while there is none.
const Ground* GardensGround() {
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  return garden != nullptr ? garden::gardenMainGetLinkedDiggableSurface(garden) : nullptr;
}

std::string SaveGardensGround() {
  const Ground* const ground = GardensGround();
  return ground != nullptr ? SaveGround(ground) : std::string();
}

void RestoreGardensGround(std::string_view text) {
  if (const Ground* const ground = GardensGround()) {
    RestoreGround(ground, text);
  } else if (!text.empty()) {
    platform::LogWarn("packets: the garden's save has mods' packets and the garden no ground to lay them on");
  }
}

// A garden just loaded: its cursors hold nothing of the last one's.
void RestorePlayersPackets(std::string_view text) {
  ForgetChoices();
  RestoreOwned(text);
}

}  // namespace

void DeclareFeature() {
  Declare();
  fabric::content::DeclareWorldSavePart({.name = "owned_packets", .save = SaveOwned, .restore = RestorePlayersPackets});
  fabric::content::DeclareWorldSavePart({.name = "packets", .save = SaveGardensGround, .restore = RestoreGardensGround});
}

void MakeAssets() {
  for (const Packet& packet : Packets()) {
    std::string why;
    if (!packet.icon.empty() && GameTextureOf(packet.icon, &why).empty()) {
      fabric::Warn(packet.mod, packet.path, "its icon cannot be used, so its base's shows: {}", why);
    }
  }
  MakeThings();
}

void WorldLeft(std::string_view /*world*/) {
  ForgetGroundLooks();
}

}  // namespace detip::native::modding::packets
