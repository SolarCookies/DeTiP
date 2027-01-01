// debug packet, native only (debug_packet.h).

#include "game/debug/debug_packet.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <vector>

#include "core/number_text.h"
#include "game/debug/debug_number.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/modding/packets/packets.h"
#include "game/modding/packets/pour.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::debug {

namespace {

namespace packets = modding::packets;

struct Pouring {
  float second = 0.0f;
  std::string packet;
  float x = 0.0f;
  float z = 0.0f;
  float radius = 0.0f;
};

struct Schedule {
  std::vector<Pouring> pourings;  // still to make
  platform::Ticks start = 0;      // the game clock (platform_time.h) as the list was given
};

Schedule& Wanted() {
  static Schedule schedule;
  return schedule;
}

// One entry of the list: "<second>:<packet>:<x>:<z>:<radius>". False when it does not read.
bool ReadEntry(std::string_view entry, Pouring& pouring) {
  std::array<std::string_view, 5> fields;
  for (std::string_view& field : fields) {
    const size_t end = std::min(entry.find(':'), entry.size());
    field = entry.substr(0, end);
    entry.remove_prefix(std::min(end + 1, entry.size()));
  }
  pouring.packet = fields[1];
  return entry.empty() && !pouring.packet.empty() && ReadNumber(fields[0], pouring.second) && ReadNumber(fields[2], pouring.x) && ReadNumber(fields[3], pouring.z) && ReadNumber(fields[4], pouring.radius) && pouring.radius > 0.0f;
}

void Make(packets::Ground* ground, const Pouring& pouring) {
  const packets::Packet* const packet = packets::FindPacket(pouring.packet);
  if (packet == nullptr) {
    platform::LogWarn("debug: --pour-packet {}: no such packet is loaded; not poured", pouring.packet);
    return;
  }
  packets::Pour(ground, *packet, pouring.x, pouring.z, pouring.radius);
  platform::LogInfo("debug: --pour-packet {}: poured at ({:.1f}, {:.1f}), radius {:.1f}", packet->path, pouring.x, pouring.z, pouring.radius);
}

}  // namespace

bool debugPacketConfigure(std::string_view list) {
  std::vector<Pouring> read;
  for (size_t at = 0; at <= list.size();) {
    const size_t end = std::min(list.find(',', at), list.size());
    if (!ReadEntry(list.substr(at, end - at), read.emplace_back())) {
      return false;
    }
    at = end + 1;
  }
  Wanted() = {.pourings = std::move(read), .start = platform::GameNow()};
  return true;
}

void debugPacketTick() {
  Schedule& wanted = Wanted();
  if (wanted.pourings.empty() || garden::gardenMainGetTopMostGardenScene() == nullptr) {
    return;
  }
  garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  packets::Ground* const ground = garden != nullptr ? garden::gardenMainGetLinkedDiggableSurface(garden) : nullptr;
  if (ground == nullptr) {
    return;
  }
  // In a recorded or replayed run the seconds count from the virtual game clock's start, as --place-prop's do.
  const platform::Ticks from = platform::GameClockIsVirtual() ? platform::kGameClockStart : wanted.start;
  const platform::Ticks elapsed = platform::GameNow() - from;
  const auto due = [elapsed](const Pouring& pouring) { return elapsed >= static_cast<platform::Ticks>(static_cast<double>(pouring.second) * static_cast<double>(platform::kTicksPerSecond)); };
  for (const Pouring& pouring : wanted.pourings) {
    if (due(pouring)) {
      Make(ground, pouring);
    }
  }
  std::erase_if(wanted.pourings, due);
}

}  // namespace detip::native::debug
