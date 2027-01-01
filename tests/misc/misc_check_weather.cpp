// misc_check's kind checks of the weather's component definitions (misc_check.h): each kind's record against the pack's
// block, read at the offsets and widths stage 1's readers read it (the beta PDB's weather definition structs; the
// snow's, which the beta does not have, as weatherSnowLoad reads it).

#include <cstdint>
#include <string>

#include "game/weather/weather_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native::weather;

constexpr size_t kAidRoom = sizeof(AssetIdString);

void Vec(Check& c, size_t at, const native::ml::mlVec& v, const std::string& name) {
  c.F32(at, v.x, name + ".x");
  c.F32(at + 4, v.y, name + ".y");
  c.F32(at + 8, v.z, name + ".z");
}

void Colour(Check& c, size_t at, const mlFloatColour_s& colour, const std::string& name) {
  c.F32(at, colour.r, name + ".r");
  c.F32(at + 4, colour.g, name + ".g");
  c.F32(at + 8, colour.b, name + ".b");
  c.F32(at + 12, colour.a, name + ".a");
}

void CheckSkyRamp(Check& c, const void* data) {
  const auto& r = *static_cast<const skyRampDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAssetId, "textureAssetId");
  c.F32(132, r.width, "width");
  c.F32(136, r.height, "height");
  c.F32(140, r.distance, "distance");
  c.U8(144, r.align, "align");
}

void CheckSkyGlow(Check& c, const void* data) {
  const auto& r = *static_cast<const skyGlowDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAssetId, "textureAssetId");
  c.F32(132, r.direction, "direction");
  c.F32(136, r.width, "width");
  c.F32(140, r.baseY, "baseY");
  c.F32(144, r.height, "height");
  c.F32(148, r.distance, "distance");
  c.F32(152, r.fadeInTime, "fadeInTime");
  c.F32(156, r.fadeFullTime, "fadeFullTime");
  c.F32(160, r.fadeOutTime, "fadeOutTime");
  Colour(c, 164, r.colour, "colour");
}

void CheckStars(Check& c, const void* data) {
  const auto& r = *static_cast<const starsDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.I32(4, r.numberOfStars, "numberOfStars");
  c.F32(8, r.planeRadius, "planeRadius");
  c.F32(12, r.planeMinHeight, "planeMinHeight");
  c.F32(16, r.planeMaxHeight, "planeMaxHeight");
  c.U8(20, r.planeBend, "planeBend");
  Colour(c, 24, r.minRGBA, "minRGBA");
  Colour(c, 40, r.maxRGBA, "maxRGBA");
  c.F32(56, r.onAM, "onAM");
  c.F32(60, r.offAM, "offAM");
  c.F32(64, r.offPM, "offPM");
  c.F32(68, r.onPM, "onPM");
}

void CheckSun(Check& c, const void* data) {
  const auto& r = *static_cast<const sunDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.I32(4, r.numberOfPhases, "numberOfPhases");
  c.I32(8, r.phaseNumber, "phaseNumber");
  c.I32(12, r.dailyCyclesPerPhase, "dailyCyclesPerPhase");
  c.T(16, kAidRoom, r.textureAssetId, "textureAssetId");
  c.T(144, kAidRoom, r.shadingTextureAssetId, "shadingTextureAssetId");
  c.T(272, kAidRoom, r.lightingTextureAssetId, "lightingTextureAssetId");
  c.T(400, kAidRoom, r.rainLightingTextureAssetId, "rainLightingTextureAssetId");
  for (uint32_t i = 0; i < 4; ++i) {
    const size_t at = 528 + i * 20;
    const sunKeyTimeDefinition_s& key = r.keytime[i];
    c.F32(at, key.time, "keytime.time");
    c.F32(at + 4, key.direction, "keytime.direction");
    c.F32(at + 8, key.elevation, "keytime.elevation");
    c.F32(at + 12, key.scale, "keytime.scale");
    c.F32(at + 16, key.glowScale, "keytime.glowScale");
  }
}

void CheckClouds(Check& c, const void* data) {
  const auto& r = *static_cast<const cloudsDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
}

void CheckPrecipitation(Check& c, const void* data) {
  const auto& r = *static_cast<const precipitationDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAssetId, "textureAssetId");
  c.I32(132, r.numberOfParticles, "numberOfParticles");
  Vec(c, 136, r.boxMinBounds, "boxMinBounds");
  Vec(c, 148, r.boxMaxBounds, "boxMaxBounds");
  c.F32(160, r.fallVelocityMin, "fallVelocityMin");
  c.F32(164, r.fallVelocityMax, "fallVelocityMax");
  c.F32(168, r.dropletWidth, "dropletWidth");
  c.T(172, kAidRoom, r.spotPertAid, "spotPertAid");
  c.T(300, kAidRoom, r.spotHlAid, "spotHlAid");
  c.T(428, kAidRoom, r.rippleAid, "rippleAid");
  c.F32(556, r.camSpotFrequency, "camSpotFrequency");
  c.F32(560, r.rippleFrequency, "rippleFrequency");
  c.F32(564, r.rippleSizeLand, "rippleSizeLand");
  c.F32(568, r.rippleSizeWater, "rippleSizeWater");
}

void Sky(Check& c, size_t at, const desaturateDefinition_s& sky, const std::string& name) {
  c.T(at, kAidRoom, sky.colourTex, name + ".colourTex");
  c.T(at + 128, kAidRoom, sky.desaturateScalarTex, name + ".desaturateScalarTex");
  c.T(at + 256, kAidRoom, sky.gainScalarTex, name + ".gainScalarTex");
}

void CheckDesaturation(Check& c, const void* data) {
  const auto& r = *static_cast<const desaturationDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  Sky(c, 4, r.clearSky, "clearSky");
  Sky(c, 388, r.cloudySky, "cloudySky");
}

void CheckFog(Check& c, const void* data) {
  const auto& r = *static_cast<const fogDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.fogTex, "fogTex");
}

void CheckHeatHaze(Check& c, const void* data) {
  const auto& r = *static_cast<const heatHazeDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.F32(4, r.noiseTileX, "noiseTileX");
  c.F32(8, r.noiseTileY, "noiseTileY");
  c.F32(12, r.scrollXPerSec, "scrollXPerSec");
  c.F32(16, r.scrollYPerSec, "scrollYPerSec");
  c.F32(20, r.maxAmount, "maxAmount");
  c.F32(24, r.minClearTime, "pinataParams.minClearTime");
  c.F32(28, r.startTime, "pinataParams.startTime");
  c.F32(32, r.endTime, "pinataParams.endTime");
}

void CheckMist(Check& c, const void* data) {
  const auto& r = *static_cast<const mistDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAid, "textureAid");
  c.F32(132, r.startTime, "pinataParams.startTime");
  c.F32(136, r.endMin, "pinataParams.endMin");
  c.F32(140, r.endMax, "pinataParams.endMax");
}

void CheckCloudTextured(Check& c, const void* data) {
  const auto& r = *static_cast<const cloudTexturedDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAid, "textureAid");
  c.T(132, kAidRoom, r.normalAid, "normalAid");
  c.F32(260, r.planeRadius, "planeRadius");
  c.F32(264, r.planeHeight, "planeHeight");
  c.F32(268, r.tiles, "tiles");
  c.F32(272, r.scrollSpeed, "scrollSpeed");
}

void CheckHorizonCloud(Check& c, const void* data) {
  const auto& r = *static_cast<const horizonCloudDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAid, "textureAid");
  c.F32(132, r.distance, "distance");
  c.F32(136, r.height, "height");
  c.I32(140, r.tileX, "tileX");
  c.T(144, kAidRoom, r.lightingAid, "lightingAid");
}

void CheckSingleClouds(Check& c, const void* data) {
  const auto& r = *static_cast<const singleCloudsDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.lightingAid, "lightingAid");
  c.I32(132, r.maxClouds, "maxClouds");
  for (uint32_t i = 0; i < 3; ++i) {
    const size_t at = 136 + i * 256;
    c.T(at, kAidRoom, r.textures[i].textureAid, "textures.textureAid");
    c.T(at + 128, kAidRoom, r.textures[i].normalMapAid, "textures.normalMapAid");
  }
}

void CheckLightning(Check& c, const void* data) {
  const auto& r = *static_cast<const lightningDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAid, "textureAid");
}

void CheckSnow(Check& c, const void* data) {
  const auto& r = *static_cast<const snowDefinition_s*>(data);
  c.U32(0, r.base.type, "type");
  c.T(4, kAidRoom, r.textureAssetId, "textureAssetId");
  c.I32(132, r.numberOfParticles, "numberOfParticles");
  Vec(c, 136, r.boxMinBounds, "boxMinBounds");
  Vec(c, 148, r.boxMaxBounds, "boxMaxBounds");
  c.F32(160, r.fallVelocity, "fallVelocity");
  for (uint32_t i = 0; i < 6; ++i) {
    c.F32(164 + i * 4, r.settings[i], "settings");
  }
}

constexpr KindCheck kChecks[] = {
    {"weather sky ramp", CheckSkyRamp},
    {"weather sky glow", CheckSkyGlow},
    {"weather stars", CheckStars},
    {"weather sun", CheckSun},
    {"weather clouds", CheckClouds},
    {"weather precipitation", CheckPrecipitation},
    {"weather desaturation", CheckDesaturation},
    {"weather fog", CheckFog},
    {"weather heat haze", CheckHeatHaze},
    {"weather mist", CheckMist},
    {"weather cloud textured", CheckCloudTextured},
    {"weather horizon cloud", CheckHorizonCloud},
    {"weather single clouds", CheckSingleClouds},
    {"weather lightning", CheckLightning},
    {"weather snow", CheckSnow},
};

}  // namespace

std::span<const KindCheck> ChecksWeather() {
  return kChecks;
}

}  // namespace detip::tests::misc
