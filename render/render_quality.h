#pragma once

// The graphics quality options (docs/native_settings.md, the Graphics page): how many grass and fur layers draw, the
// shadow maps' resolution, how far models and fur keep their detail, and the bloom, depth of field and anti-aliasing.
// The PC settings set them (game/settings), the game's draw builders and the renderer read them as they make and record
// each frame, so a change shows from the next frame. Each default draws the picture the original does. Nothing here
// reaches the simulation: they only change what is drawn, so replays play the same with any of them.

#include <atomic>
#include <cstdint>

namespace detip::native::render::quality {

// The original's counts: the grass's shell layers (the garden's and the race's) and the most fur shells a model draws.
inline constexpr int32_t kOriginalGrassLayers = 12;
inline constexpr int32_t kOriginalFurLayers = 16;

// The sun shadow maps' side against the original's 1344 texels. Off draws no shadow casters and leaves every point lit.
enum class ShadowResolution : uint8_t { kOff, kHalf, kOriginal, kDouble, kQuadruple };

// The anti-aliasing of the 3D view, before the UI draws over it. The renderer draws one sample a pixel (the console
// drew two), so Off is the picture as it is drawn; SMAA (Subpixel Morphological Anti-Aliasing) smooths its edges.
enum class AntiAliasing : uint8_t { kOff, kSmaa };

// How the fur's shells draw. Translucent, the original: each shell blended over what is behind it by its mask's alpha,
// which gives the paper strands their soft, see through look. Masked: each texel of a shell drawn fully opaque or not at
// all, by its alpha against kFurMaskCutout (a masked blend mode, as engines call it), so the strands look solid.
enum class FurStyle : uint8_t { kTranslucent, kMasked };
inline constexpr float kFurMaskCutout = 0.5f;

// The widest a part picture of a mod's pinata pattern is drawn at (textures/pattern_textures.h), its maps at half of it: a
// larger file is made smaller as it is read.
inline constexpr uint32_t kUsualPatternSize = 2048;

namespace detail {
inline std::atomic<int32_t> grassLayers{kOriginalGrassLayers};
inline std::atomic<int32_t> furLayers{kOriginalFurLayers};
inline std::atomic<uint8_t> shadowResolution{uint8_t(ShadowResolution::kOriginal)};
inline std::atomic<float> lodDistance{1.0f};
inline std::atomic<float> furLodDistance{1.0f};
inline std::atomic<uint8_t> furStyle{uint8_t(FurStyle::kTranslucent)};
inline std::atomic<uint32_t> patternSize{kUsualPatternSize};
inline std::atomic<bool> bloom{true};
inline std::atomic<bool> depthOfField{true};
inline std::atomic<bool> lightPost{false};
inline std::atomic<uint8_t> antiAliasing{uint8_t(AntiAliasing::kOff)};
inline std::atomic<bool> improvedLighting{false};
inline std::atomic<float> gardenLights{1.0f};
inline std::atomic<float> emissiveLights{0.5f};
inline std::atomic<bool> cursorLight{true};
inline std::atomic<bool> cursorColourGlow{true};
inline std::atomic<float> moonlitNights{0.0f};
inline std::atomic<float> softShadows{0.0f};
inline std::atomic<float> softOcclusion{0.0f};
inline std::atomic<float> paperLight{0.0f};
inline std::atomic<float> skyAndFog{0.0f};
inline std::atomic<float> softBloom{0.0f};
inline std::atomic<float> rayShadows{0.0f};
inline std::atomic<float> rayOcclusion{0.0f};
inline std::atomic<float> rayBounce{0.0f};
inline std::atomic<uint8_t> rayReflections{0};
inline std::atomic<float> rayLights{0.0f};
inline std::atomic<uint8_t> lightTest{0};
}  // namespace detail

// The grass's shell layers, 0 (none: the ground alone) to kOriginalGrassLayers.
inline int32_t GrassLayers() { return detail::grassLayers.load(std::memory_order_relaxed); }
inline void SetGrassLayers(int32_t layers) { detail::grassLayers.store(layers, std::memory_order_relaxed); }

// The most fur shells a model draws, 0 (the base layer alone) to kOriginalFurLayers.
inline int32_t FurLayers() { return detail::furLayers.load(std::memory_order_relaxed); }
inline void SetFurLayers(int32_t layers) { detail::furLayers.store(layers, std::memory_order_relaxed); }

inline ShadowResolution Shadows() { return ShadowResolution(detail::shadowResolution.load(std::memory_order_relaxed)); }
inline void SetShadows(ShadowResolution resolution) { detail::shadowResolution.store(uint8_t(resolution), std::memory_order_relaxed); }

// How far models keep each level of detail against the original (2 keeps it twice as far); 0 keeps every model at its
// most detailed level at any distance. The fur's own level of detail (its shell count by the share of the screen a model
// takes) has its own.
inline float LodDistance() { return detail::lodDistance.load(std::memory_order_relaxed); }
inline void SetLodDistance(float scale) { detail::lodDistance.store(scale, std::memory_order_relaxed); }
inline float FurLodDistance() { return detail::furLodDistance.load(std::memory_order_relaxed); }
inline void SetFurLodDistance(float scale) { detail::furLodDistance.store(scale, std::memory_order_relaxed); }
inline FurStyle FurStyleMode() { return FurStyle(detail::furStyle.load(std::memory_order_relaxed)); }
inline void SetFurStyle(FurStyle style) { detail::furStyle.store(uint8_t(style), std::memory_order_relaxed); }
inline uint32_t PatternSize() { return detail::patternSize.load(std::memory_order_relaxed); }
inline void SetPatternSize(uint32_t largest) { detail::patternSize.store(largest, std::memory_order_relaxed); }

inline bool Bloom() { return detail::bloom.load(std::memory_order_relaxed); }
inline void SetBloom(bool on) { detail::bloom.store(on, std::memory_order_relaxed); }
inline bool DepthOfField() { return detail::depthOfField.load(std::memory_order_relaxed); }
inline void SetDepthOfField(bool on) { detail::depthOfField.store(on, std::memory_order_relaxed); }

// The exposure's and the bloom's levels in fewer passes than the original's, very near it (post/post_work_frame.cpp): each
// small pass is dear on a phone's GPU. Set by the platform (game/settings/settings_defaults.h), not an option.
inline bool LightPost() { return detail::lightPost.load(std::memory_order_relaxed); }
inline void SetLightPost(bool on) { detail::lightPost.store(on, std::memory_order_relaxed); }

inline AntiAliasing AntiAliasingMode() { return AntiAliasing(detail::antiAliasing.load(std::memory_order_relaxed)); }
inline void SetAntiAliasing(AntiAliasing mode) { detail::antiAliasing.store(uint8_t(mode), std::memory_order_relaxed); }

// The deferred renderer's improved lighting (docs/native_deferred.md 3.2 and 11.8): Improved Lighting switches it on,
// and each of its options then lights at its own strength (0 off, 1 the house style's). Garden Lights: the scene's point
// lights light the garden around them; Emissive Lights: models with a glowing texture light their surroundings. Only the
// deferred renderer draws them; the forward path never reads these.
inline bool ImprovedLighting() { return detail::improvedLighting.load(std::memory_order_relaxed); }
inline void SetImprovedLighting(bool on) { detail::improvedLighting.store(on, std::memory_order_relaxed); }
inline void SetGardenLights(float strength) { detail::gardenLights.store(strength, std::memory_order_relaxed); }
inline void SetEmissiveLights(float strength) { detail::emissiveLights.store(strength, std::memory_order_relaxed); }
// The strengths that light this frame: 0 while Improved Lighting is off.
inline float GardenLights() { return ImprovedLighting() ? detail::gardenLights.load(std::memory_order_relaxed) : 0.0f; }
inline float EmissiveLights() { return ImprovedLighting() ? detail::emissiveLights.load(std::memory_order_relaxed) : 0.0f; }
// Cursor Light (docs/native_deferred.md 11.18): off, the cursor's white pool (the game's own pool lifting the night round
// it, and the improved lighting's warm light for it) is left out, while its wedges' coloured lights stay. Always on
// while Improved Lighting is off, so the game's own look is untouched.
inline void SetCursorLight(bool on) { detail::cursorLight.store(on, std::memory_order_relaxed); }
inline bool CursorLight() { return !ImprovedLighting() || detail::cursorLight.load(std::memory_order_relaxed); }
// Cursor Colour Glow (docs/native_deferred.md 11.24): the coloured glow the cursor's wedges cast on the ground, native
// only: the improved lighting's wedge lights and, with Ray Traced Lights, the glowing tops. The wedges themselves and
// Garden Lights' other lights are not its business.
inline void SetCursorColourGlow(bool on) { detail::cursorColourGlow.store(on, std::memory_order_relaxed); }
inline bool CursorColourGlow() { return detail::cursorColourGlow.load(std::memory_order_relaxed); }
// Moonlit Nights (docs/native_deferred.md 11.10): the night lit by a cool moon instead of the game's grey tint, darker,
// with the lights and glowing things showing in their own colours. The strength is how dark the night gets: 0 off (the
// game's own night), up to 1 the darkest.
inline void SetMoonlitNights(float strength) { detail::moonlitNights.store(strength, std::memory_order_relaxed); }
inline float MoonlitNights() { return ImprovedLighting() ? detail::moonlitNights.load(std::memory_order_relaxed) : 0.0f; }

// The improved lighting's softer looks (docs/native_deferred.md 11.14), each at its strength (0 off, 1 the house style's)
// and 0 while Improved Lighting is off. Soft Shadows: the sun's shadows sampled wider, their edges smoother, and filled
// a little with the sky's light rather than left grey. Soft Occlusion: a gentle darkening, tinted by the ambient light,
// where surfaces close in on each other, never black. Paper Light: light that wraps round the pinatas' paper and fur and
// a soft rim on their edges. Sky and Fog: the fog takes the sky's colour. Soft Bloom: a wider, gentler bloom.
inline void SetSoftShadows(float strength) { detail::softShadows.store(strength, std::memory_order_relaxed); }
inline void SetSoftOcclusion(float strength) { detail::softOcclusion.store(strength, std::memory_order_relaxed); }
inline void SetPaperLight(float strength) { detail::paperLight.store(strength, std::memory_order_relaxed); }
inline void SetSkyAndFog(float strength) { detail::skyAndFog.store(strength, std::memory_order_relaxed); }
inline void SetSoftBloom(float strength) { detail::softBloom.store(strength, std::memory_order_relaxed); }
inline float SoftShadows() { return ImprovedLighting() ? detail::softShadows.load(std::memory_order_relaxed) : 0.0f; }
inline float SoftOcclusion() { return ImprovedLighting() ? detail::softOcclusion.load(std::memory_order_relaxed) : 0.0f; }
inline float PaperLight() { return ImprovedLighting() ? detail::paperLight.load(std::memory_order_relaxed) : 0.0f; }
inline float SkyAndFog() { return ImprovedLighting() ? detail::skyAndFog.load(std::memory_order_relaxed) : 0.0f; }
inline float SoftBloom() { return ImprovedLighting() ? detail::softBloom.load(std::memory_order_relaxed) : 0.0f; }

// The ray traced lighting (docs/native_sdl_raytracing.md 12): Ray Traced Shadows at their softness (0 off, 1 the house
// style's light size) and Ray Traced Occlusion at its strength (0 off, 1 the house style's). They light only while the
// renderer traces rays (Ray Tracing on, the Renderer at Deferred, a device with ray queries), whatever Improved Lighting
// says; the renderer reads them each frame.
inline void SetRayShadows(float softness) { detail::rayShadows.store(softness, std::memory_order_relaxed); }
inline void SetRayOcclusion(float strength) { detail::rayOcclusion.store(strength, std::memory_order_relaxed); }
inline float RayShadows() { return detail::rayShadows.load(std::memory_order_relaxed); }
inline float RayOcclusion() { return detail::rayOcclusion.load(std::memory_order_relaxed); }
// Ray Traced Bounce (docs/native_sdl_raytracing.md 13): the light that bounces off what the sun and the rooms' lights
// light, and the glowing things' light through a grid of traced probes, at its strength (0 off, 1 the house style's).
// Set only while Ray Tracing is on; it lights only while the renderer traces rays, whatever Improved Lighting says.
inline void SetRayBounce(float strength) { detail::rayBounce.store(strength, std::memory_order_relaxed); }
inline float RayBounce() { return detail::rayBounce.load(std::memory_order_relaxed); }
// Ray Traced Reflections (docs/native_sdl_raytracing.md 16): what reflects the scene by tracing rays from the pixel it
// draws, in place of the game's screen space trace and its environment cube: nothing, the water, or the water and every
// surface that reflects the environment cube. Set only while Ray Tracing is on; it reflects only while the renderer traces
// rays.
enum class RayReflections : uint8_t { kOff, kWater, kAll };
inline void SetRayReflections(RayReflections mode) { detail::rayReflections.store(uint8_t(mode), std::memory_order_relaxed); }
inline RayReflections RayReflectionsMode() { return RayReflections(detail::rayReflections.load(std::memory_order_relaxed)); }
// Ray Traced Lights (docs/native_sdl_raytracing.md 17): the improved lighting's lights at night traced per pixel, with
// their shadows and the shape of what glows, in the place of their pools, at its strength (0 off, 1 the house style's).
// Set only while Ray Tracing is on with the Renderer at Deferred.
inline void SetRayLights(float strength) { detail::rayLights.store(strength, std::memory_order_relaxed); }
inline float RayLights() { return detail::rayLights.load(std::memory_order_relaxed); }

// The lighting test (--light-test, app/main.cpp; docs/native_sdl_raytracing.md 18), for looking at emitted light alone.
// White: every light of the game off (the sun, the moon and the sky's light, the ambient, the rooms' lights and every
// point light), every surface's colour white and the grass's shells left out, and the title's logo drawn as an emitter
// glowing in its own texture's colours, so the only light in the scene is what glowing surfaces give. Not a setting:
// only the command line sets it, for the run.
enum class LightTest : uint8_t { kOff, kWhite };
inline void SetLightTest(LightTest mode) { detail::lightTest.store(uint8_t(mode), std::memory_order_relaxed); }
inline LightTest LightTestMode() { return LightTest(detail::lightTest.load(std::memory_order_relaxed)); }
inline bool WhiteLightTest() { return LightTestMode() == LightTest::kWhite; }

// Whether layer `index` of the layers first..last is one of `wanted` drawn of them: spread evenly over the range and
// always the last (the outermost), so fewer layers keep the grass's and the fur's full height, only sparser. All of them
// when wanted covers the range, none when it is 0.
inline bool LayerDrawn(int32_t index, int32_t first, int32_t last, int32_t wanted) {
  const int32_t count = last - first + 1;
  if (wanted >= count) {
    return true;
  }
  if (wanted <= 0 || index < first || index > last) {
    return false;
  }
  for (int32_t j = 1; j <= wanted; ++j) {
    if (first - 1 + (j * count + wanted - 1) / wanted == index) {
      return true;
    }
  }
  return false;
}

// Whether grass shell layer `layer` (0 to kOriginalGrassLayers - 1, the bottom first) draws at the Grass Layers option:
// the bottom one whenever any do (it holds the grass's colour at the ground), the rest spread over the layers above.
inline bool GrassLayerDrawn(int32_t layer) {
  const int32_t wanted = GrassLayers();
  if (wanted <= 0 || WhiteLightTest()) {
    return false;
  }
  return layer == 0 || LayerDrawn(layer, 1, kOriginalGrassLayers - 1, wanted - 1);
}

}  // namespace detip::native::render::quality
