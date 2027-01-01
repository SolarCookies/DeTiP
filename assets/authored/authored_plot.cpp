#include "assets/authored/authored_plot.h"

#include <algorithm>
#include <array>
#include <vector>

namespace detip::native::assets::authored {

namespace {

using json = nlohmann::json;

constexpr uint32_t kSide = 129;  // corners along a side of the plot, as every garden of the game's has
constexpr std::array<PlotGround, 3> kKinds = {{{"sand", "sand"}, {"snow", "snow"}, {"grass", "grass"}}};
constexpr std::array<std::string_view, 6> kFields = {"height", "undried", "long_grass", "grass", "snow", "sand"};
constexpr std::string_view kUndried = "undried";  // whole wherever the game's ground has not been dried out by something

}  // namespace

std::span<const PlotGround> PlotGrounds() {
  return kKinds;
}

const PlotGround* FindPlotGround(std::string_view name) {
  const auto found = std::ranges::find(kKinds, name, &PlotGround::name);
  return found != kKinds.end() ? &*found : nullptr;
}

json GardenSetup(const PlotGround& ground, GlbWriter& writer) {
  const uint32_t none = writer.AddFloats(std::vector<float>(size_t{kSide} * kSide, 0.0f), 1);
  const uint32_t whole = writer.AddFloats(std::vector<float>(size_t{kSide} * kSide, 1.0f), 1);
  json fields = json::object();
  for (const std::string_view field : kFields) {
    fields[field] = field == ground.field || field == kUndried ? whole : none;
  }
  return {{"row_stride", kSide}, {"fields", std::move(fields)}, {"perimeter", json::array()}, {"long_grass", json::array()}, {"water", json::array()}};
}

}  // namespace detip::native::assets::authored
