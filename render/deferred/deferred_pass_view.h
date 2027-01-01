#pragma once

// The Deferred Pass option (docs/native_deferred.md 11.19): what the screen shows of the deferred renderer's frame. Final
// is the game's picture. Debug is every pass at once, the picture in the middle and the passes on tiles round it, and
// the rest are each pass on its own over the whole screen, the UI still drawn over it.
//
// The option is set from the game's thread (game/settings) and read by the renderer once a frame, which draws the view
// (deferred/deferred_debug_view.h) and says which view it drew and which of its passes had anything this frame, so the
// labels the HUD writes over the tiles (game/render/render_hud.cpp) match the picture.

#include <array>
#include <atomic>
#include <cstdint>
#include <string_view>

namespace detip::native::render::deferred {

// The views, in the option's order.
enum class PassView : uint8_t {
  kFinal,
  kDebug,
  kBaseColour,   // the G-buffer's base colour, what the diffuse and ambient light multiply
  kNormal,       // the surface's normal in the world, x red, y green, z blue
  kDepth,        // how far each pixel is from the camera, near dark, far light
  kSpecular,     // the G-buffer's specular colour (the ground: its strength in red, its unshadowed mask in green)
  kRim,          // the velvet ramp's colour, the pinatas' paper rim
  kEmissive,     // what glows by itself
  kLightRows,    // which lighting lit each pixel: the sun gold, the ground blue, a room's lights pink; pinatas cyan
  kLighting,     // the light falling on each pixel, as if every surface were white
  kSunShadow,    // the sun's shadow the lighting used, white lit, black shadowed
  kOcclusion,    // the improved lighting's occlusion, traced or from the screen; white where it has none
  kLightPools,   // the improved lighting's point lights: the garden's lamps, glowing things, the cursor's light
  kRayBounce,    // the ray traced bounce's light
  kScreenMask,   // the game's own screen space mask: the ground's shadow in red, its occlusion in green
  kShadowMap,    // the sun's inner shadow map, as depth
  kLitScene,     // the scene straight after the lighting pass, before anything drawn forward
  kOpaque,       // the scene after the opaque step: the fur, the grass and the rest drawn forward over the lit scene
  // The forward draws, each group alone over the lit scene dimmed:
  kFur,          // the furs' shells (a fur's base is the opaque scene's)
  kGrass,        // the grass shells, the long grass fins and patches
  kWater,        // the water
  kTransparents, // the blended models
  kParticles,    // the particles
  kNightGlow,    // the improved lighting's glow target, which the night keeps bright
  kCount,
};

struct PassViewInfo {
  PassView view;
  std::string_view name;   // the setting's text
  std::string_view label;  // what the option and the tiles call it
};

inline constexpr std::array<PassViewInfo, size_t(PassView::kCount)> kPassViews = {{
    {PassView::kFinal, "final", "Final"},
    {PassView::kDebug, "debug", "Debug"},
    {PassView::kBaseColour, "base_colour", "Base Colour"},
    {PassView::kNormal, "normal", "Normal"},
    {PassView::kDepth, "depth", "Depth"},
    {PassView::kSpecular, "specular", "Specular"},
    {PassView::kRim, "rim", "Rim"},
    {PassView::kEmissive, "emissive", "Emissive"},
    {PassView::kLightRows, "light_rows", "Light Rows"},
    {PassView::kLighting, "lighting", "Lighting"},
    {PassView::kSunShadow, "sun_shadow", "Sun Shadow"},
    {PassView::kOcclusion, "occlusion", "Occlusion"},
    {PassView::kLightPools, "light_pools", "Light Pools"},
    {PassView::kRayBounce, "ray_bounce", "Ray Bounce"},
    {PassView::kScreenMask, "screen_mask", "Screen Mask"},
    {PassView::kShadowMap, "shadow_map", "Shadow Map"},
    {PassView::kLitScene, "lit_scene", "Lit Scene"},
    {PassView::kOpaque, "opaque", "Opaque"},
    {PassView::kFur, "fur", "Fur"},
    {PassView::kGrass, "grass", "Grass"},
    {PassView::kWater, "water", "Water"},
    {PassView::kTransparents, "transparents", "Transparents"},
    {PassView::kParticles, "particles", "Particles"},
    {PassView::kNightGlow, "night_glow", "Night Glow"},
}};

inline constexpr const PassViewInfo& PassViewInfoOf(PassView view) { return kPassViews[size_t(view)]; }

// The view a setting's text names; Final for any other text.
inline PassView PassViewOf(std::string_view name) {
  for (const PassViewInfo& info : kPassViews) {
    if (info.name == name) {
      return info.view;
    }
  }
  return PassView::kFinal;
}

// Debug's layout: the screen in a grid of 6 by 6 cells, the picture over the middle 4 by 4 and a pass on each of the 20
// cells round it, in this order: the top row left to right, the left and right columns top to bottom, the bottom row.
// The Screen Mask and the Shadow Map are shown only on their own.
inline constexpr uint32_t kMosaicCells = 6;
inline constexpr std::array<PassView, 20> kMosaicTiles = {
    PassView::kBaseColour, PassView::kNormal,    PassView::kDepth,    PassView::kSpecular,     PassView::kRim,       PassView::kEmissive,
    PassView::kLightRows,  PassView::kLighting,  PassView::kSunShadow, PassView::kOcclusion,
    PassView::kLightPools, PassView::kRayBounce, PassView::kLitScene, PassView::kOpaque,
    PassView::kFur,        PassView::kGrass,     PassView::kWater,    PassView::kTransparents, PassView::kParticles, PassView::kNightGlow,
};

// A rectangle in shares of the screen: left, top, right, bottom.
struct ScreenRect {
  float left = 0.0f, top = 0.0f, right = 1.0f, bottom = 1.0f;
};

// Tile `index` of kMosaicTiles.
inline constexpr ScreenRect MosaicTileRect(uint32_t index) {
  constexpr uint32_t last = kMosaicCells - 1;
  constexpr uint32_t side = kMosaicCells - 2;  // the cells of a column between the top and bottom rows
  uint32_t column = 0, row = 0;
  if (index < kMosaicCells) {
    column = index;
  } else if (index < kMosaicCells + side) {
    row = index - kMosaicCells + 1;
  } else if (index < kMosaicCells + 2 * side) {
    column = last;
    row = index - kMosaicCells - side + 1;
  } else {
    column = index - kMosaicCells - 2 * side;
    row = last;
  }
  const float cell = 1.0f / float(kMosaicCells);
  return {float(column) * cell, float(row) * cell, float(column + 1) * cell, float(row + 1) * cell};
}

// The picture's rectangle in Debug.
inline constexpr ScreenRect MosaicFinalRect() {
  const float cell = 1.0f / float(kMosaicCells);
  return {cell, cell, float(kMosaicCells - 1) * cell, float(kMosaicCells - 1) * cell};
}

namespace detail {
inline std::atomic<uint32_t> passViewWanted{uint32_t(PassView::kFinal)};
inline std::atomic<uint64_t> passViewShown{0};
}  // namespace detail

// The game's thread: the view the option asks for (Final unless the Renderer is Deferred).
inline void SetPassView(PassView view) { detail::passViewWanted.store(uint32_t(view), std::memory_order_relaxed); }
inline PassView WantedPassView() { return PassView(detail::passViewWanted.load(std::memory_order_relaxed)); }

// The render thread, each frame: the view it drew (Final when the frame was not drawn deferred) and which passes had
// anything to show (a bit per PassView). Any thread: what it said last.
struct ShownPassView {
  PassView view = PassView::kFinal;
  uint32_t active = 0;
  bool Active(PassView pass) const { return (active >> uint32_t(pass)) & 1u; }
};
inline void SetShownPassView(const ShownPassView& shown) { detail::passViewShown.store(uint64_t(shown.view) << 32 | shown.active, std::memory_order_relaxed); }
inline ShownPassView GetShownPassView() {
  const uint64_t packed = detail::passViewShown.load(std::memory_order_relaxed);
  return {PassView(packed >> 32), uint32_t(packed)};
}

}  // namespace detip::native::render::deferred
