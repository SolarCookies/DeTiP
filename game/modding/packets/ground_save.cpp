#include "game/modding/packets/ground_save.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "game/modding/packets/packets.h"
#include "platform/platform_log.h"

namespace detip::native::modding::packets {

namespace {

using nlohmann::json;

constexpr int kFormat = 1;
constexpr uint32_t kAcross = 129;
static_assert(kAcross * kAcross == diggablesurface::kGridVertices);

// A row's runs for one base; null when all of it is the game's own.
json RunsOf(const Ground* ground, Base base, uint32_t row) {
  json runs = json::array();
  bool any = false;
  uint32_t from = 0;
  uint16_t surface = SurfaceAt(ground, base, row * kAcross);
  for (uint32_t z = 1; z <= kAcross; ++z) {
    const std::optional<uint16_t> next = z < kAcross ? std::optional(SurfaceAt(ground, base, row * kAcross + z)) : std::nullopt;
    if (next == surface) {
      continue;
    }
    runs.push_back(json::array({z - from, PathOfSurface(surface)}));
    any |= surface != 0;
    from = z;
    surface = next.value_or(0);
  }
  return any ? runs : json();
}

// A restore under way: the layer it fills, and how many vertices each path that shows no look of its own has.
struct Restoring {
  const Ground* ground = nullptr;
  GroundLayer* layer = nullptr;
  size_t vertices = 0;
  std::map<std::string, size_t> unseen;
};

bool ShowsAs(uint16_t surface, Base base) {
  const Packet* const packet = PacketOfSurface(surface);
  return packet != nullptr && packet->base == base;
}

// One run, from vertex z of its row; where the next begins, or none for a run that is not one.
std::optional<uint32_t> ReadRun(Restoring& restoring, Base base, uint32_t row, uint32_t z, const json& run) {
  if (!run.is_array() || run.size() != 2 || !run[0].is_number_unsigned() || !run[1].is_string()) {
    return std::nullopt;
  }
  const uint32_t end = z + std::min(run[0].get<uint32_t>(), kAcross - z);
  const std::string& path = run[1].get_ref<const std::string&>();
  const uint16_t surface = path.empty() ? uint16_t{0} : SurfaceOfPath(path);
  if (surface == 0) {
    return end;
  }
  const float* const field = FieldOf(restoring.ground->field, base);
  for (uint32_t vertex = row * kAcross + z; vertex < row * kAcross + end; ++vertex) {
    if (field[vertex] > 0.0f) {
      restoring.layer->Set(base, vertex, surface);
      ++restoring.vertices;
      if (!ShowsAs(surface, base)) {
        ++restoring.unseen[path];
      }
    }
  }
  return end;
}

void ReadRows(Restoring& restoring, Base base, const json& rows) {
  for (const json& entry : rows) {
    if (!entry.is_object() || !entry.contains("row") || !entry["row"].is_number_unsigned() || entry["row"].get<uint32_t>() >= kAcross || !entry.contains("runs")) {
      continue;
    }
    std::optional<uint32_t> z = 0;
    for (const json& run : entry["runs"]) {
      z = ReadRun(restoring, base, entry["row"].get<uint32_t>(), *z, run);
      if (!z) {
        break;
      }
    }
  }
}

}  // namespace

std::string SaveGround(const Ground* ground) {
  if (LayerOf(ground) == nullptr) {
    return {};
  }
  json save;
  for (const Base base : kBases) {
    json rows = json::array();
    for (uint32_t row = 0; row < kAcross; ++row) {
      if (json runs = RunsOf(ground, base, row); !runs.is_null()) {
        rows.push_back({{"row", row}, {"runs", std::move(runs)}});
      }
    }
    if (!rows.empty()) {
      save[std::string(NameOf(base))] = std::move(rows);
    }
  }
  if (save.is_null()) {
    return {};
  }
  save["format"] = kFormat;
  return save.dump();
}

void RestoreGround(const Ground* ground, std::string_view text) {
  ForgetLayer(ground);
  if (text.empty()) {
    return;
  }
  const json save = json::parse(text, nullptr, false);
  const auto format = save.is_object() ? save.find("format") : save.end();
  if (format == save.end() || *format != kFormat) {
    platform::LogWarn("packets: the garden's part of the mods' packets cannot be read; its ground is the game's own");
    return;
  }
  Restoring restoring{.ground = ground, .layer = &MakeLayer(ground)};
  for (const Base base : kBases) {
    if (const auto rows = save.find(NameOf(base)); rows != save.end() && rows->is_array()) {
      ReadRows(restoring, base, *rows);
    }
  }
  platform::LogInfo("packets: {} vertices of the mods' packets are back on the ground", restoring.vertices);
  for (const auto& [path, vertices] : restoring.unseen) {
    platform::LogWarn("packets: {} is not loaded, or pours as something else now: its {} vertices look like the game's own and are saved as they were", path, vertices);
  }
}

}  // namespace detip::native::modding::packets
