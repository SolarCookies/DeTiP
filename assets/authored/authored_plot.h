#pragma once

// What the plot in the middle of an author's land starts as (docs/native_fabric_models.md, 4, The ground of the plot): the
// "garden setup" the game's own backdrops have, for a level plot of one ground all over.

#include <span>
#include <string_view>

#include <nlohmann/json.hpp>

#include "assets/authored/glb_writer.h"

namespace detip::native::assets::authored {

struct PlotGround {
  std::string_view name;
  std::string_view field;  // of the setup's fields, the one that is whole
};
std::span<const PlotGround> PlotGrounds();
// Null for a name that is none.
const PlotGround* FindPlotGround(std::string_view name);

// The model's "garden_setup" unit. The meshes the game's backdrops have in it, of long grass, water and the plot's rim, are
// the author's own land's to have, so there are none.
nlohmann::json GardenSetup(const PlotGround& ground, GlbWriter& writer);

}  // namespace detip::native::assets::authored
