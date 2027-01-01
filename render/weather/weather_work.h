#pragma once

// The weather's draws in a pass (docs/native_renderer.md 3.10, docs/re/weather_draw.md): the native weather
// components' render slots (game/weather/weather_components) each add their draws to one WeatherWork of the pass, in
// the game's order, as the old game's native weather built its effect draws (src/native/effects/native_weather.cpp,
// ported here). A draw names its program, its mesh by BufferId (the components' meshes are made once, when they load),
// its whole draw state and its constants.

#include <array>
#include <cstdint>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::weather {

// The shader pairs (shaders/render_weather.hlsl).
enum class WeatherProgram : uint8_t {
  kSky,           // WeatherSkyVS / WeatherSkyPS: the sky ring, position and uv
  kStars,         // WeatherStarsVS / WeatherStarsPS: points, position and colour
  kTexColour,     // WeatherUvVS / WeatherTexColourPS: the sun, the moon, the cloud dome, the lightning, position and uv
  kCloudHalo,     // WeatherCloudVS / WeatherCloudHaloPS: the horizon band and the cloud sprites over the open sky
  kCloudHaloDim,  // WeatherCloudVS / WeatherCloudHaloDimPS: the cloud sprites behind other clouds
  kCloudLit,      // the same two with a normal map: WeatherCloudLitPS and WeatherCloudLitHaloPS
  kCloudLitHalo,
  kRain,          // WeatherRainVS / WeatherTexPS: a quad a streak
  kSnow,          // WeatherSnowVS / WeatherSnowPS: a quad a flake, textures[0] and [1] the snowflake's two slices
  kCount,
};

// A quad list's vertices come four a quad and are drawn through the renderer's own index list, so the vertex's number is
// the game's.
enum class WeatherTopology : uint8_t { kPointList, kTriangleStrip, kQuadList };

// g_Flags.x bits.
constexpr uint32_t kFlagToneMap = 1;
constexpr uint32_t kFlagReversedDepth = 2;  // set by the renderer from the pass' view

// WeatherConstants (shaders/render_weather.hlsl, b0 space 4), field for field. Matrices are the game's constant rows
// (register i is row i, the transpose of the D3DX matrix).
struct WeatherConstants {
  float world_view_projection[4][4];
  float world[4][4];
  float sky_colour_a[4];
  float sky_colour_b[4];
  float sky_light[4];
  uint32_t flags[4];
  float colour[4];                 // the stars' and the textured types' tint, the alpha a scale
  float cloud_colour[4];           // a cloud's colour, its alpha a scale
  float cloud_halo[4];             // the sun on the screen (clip space after the divide), the halo's strength
  float cloud_light_direction[4];  // the sun in the cloud's space
  float cloud_lit_colour[4];       // and its colour, the cloud's alpha in w
  float cloud_ambient[4];
  float precipitation_scroll[4];   // rain and snow: the box they are wrapped in, and their quads' sides
  float precipitation_box_min[4];
  float precipitation_box_size[4];
  float precipitation_side_base[4];
  float precipitation_side[4];
  float precipitation_fall_base[4];
  float precipitation_fall[4];
  float snow_sway[4];              // the phase, the radius, the distances the flakes fade from and to
  float snow_height[4];            // the heights they fade from and to, the camera's
  float alpha_reference[4];        // the alpha test's (GREATER)
  uint32_t texture_borders[2][4];  // x: each texture's border mode (frame::BorderMode), filled by the renderer
};
static_assert(sizeof(WeatherConstants) == 480, "WeatherConstants must match the shader's constant buffer");

struct WeatherDraw {
  WeatherProgram program = WeatherProgram::kSky;
  WeatherTopology topology = WeatherTopology::kTriangleStrip;
  BufferId vertices;
  uint32_t vertex_count = 0;
  BlendState blend;
  DepthState depth;
  StencilState stencil;
  std::array<TextureRef, 2> textures{};
  WeatherConstants constants{};
};

class WeatherWork final : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // weather_work_frame.cpp

  std::vector<WeatherDraw> draws;  // in the game's order
};

}  // namespace detip::native::render::weather
