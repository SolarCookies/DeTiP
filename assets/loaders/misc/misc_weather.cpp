// The misc loader's kinds of the weather's component definitions (misc_kinds.h): each fills the definition record its
// component type reads (game/weather/weather_types.h) from the json's fields by name (docs/native_install.md 10.4,
// Weather). The scene scripts' Setup_AddWeatherComponent opens the asset and hands the record to weatherNewComponent,
// which reads the type from its header and gives the whole record to the type's constructor.

#include <algorithm>
#include <format>
#include <initializer_list>
#include <string>
#include <utility>

#include "assets/loaders/misc/misc_kinds.h"
#include "game/weather/weather_types.h"

namespace detip::native::assets::misc {

namespace {

using records::Fields;
using namespace weather;

// The header's type, which must be the kind's (a sun's definition is the sun's or the moon's): weatherNewComponent hands
// the record to the constructor of the type it names, which reads it as that type's record.
void ReadType(Fields& fields, weatherComponentDefinition_s& base, std::initializer_list<weatherComponentType> kindTypes) {
  fields.Read("type", base.type);
  if (fields.Has("type") && std::ranges::find(kindTypes, static_cast<weatherComponentType>(base.type)) == kindTypes.end()) {
    fields.Refuse(std::format("its type {} is not a component type its kind \"{}\" holds", base.type, fields.Record().kind));
  }
}

// Three floats into a vector, from a field of three.
void ReadVec(Fields& fields, std::string_view name, ml::mlVec& out) {
  float values[3] = {};
  fields.Read(name, values);
  out = {values[0], values[1], values[2]};
}

// Four floats into a colour, red first, from a field of four.
void ReadColour(Fields& fields, std::string_view name, mlFloatColour_s& out) {
  float values[4] = {};
  fields.Read(name, values);
  out = {values[0], values[1], values[2], values[3]};
}

bool SkyRamp(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  skyRampDefinition_s definition{};
  ReadType(fields, definition.base, {kSkyRamp});
  fields.Text("textureAssetId", definition.textureAssetId);
  fields.Read("width", definition.width);
  fields.Read("height", definition.height);
  fields.Read("distance", definition.distance);
  fields.Read("align", definition.align);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool SkyGlow(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  skyGlowDefinition_s definition{};
  ReadType(fields, definition.base, {kSkyGlow});
  fields.Text("textureAssetId", definition.textureAssetId);
  fields.Read("direction", definition.direction);
  fields.Read("width", definition.width);
  fields.Read("baseY", definition.baseY);
  fields.Read("height", definition.height);
  fields.Read("distance", definition.distance);
  fields.Read("fadeInTime", definition.fadeInTime);
  fields.Read("fadeFullTime", definition.fadeFullTime);
  fields.Read("fadeOutTime", definition.fadeOutTime);
  ReadColour(fields, "colour", definition.colour);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Stars(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  starsDefinition_s definition{};
  ReadType(fields, definition.base, {kStars});
  fields.Read("numberOfStars", definition.numberOfStars);
  fields.Read("planeRadius", definition.planeRadius);
  fields.Read("planeMinHeight", definition.planeMinHeight);
  fields.Read("planeMaxHeight", definition.planeMaxHeight);
  fields.Read("planeBend", definition.planeBend);
  ReadColour(fields, "minRGBA", definition.minRGBA);
  ReadColour(fields, "maxRGBA", definition.maxRGBA);
  fields.Read("onAM", definition.onAM);
  fields.Read("offAM", definition.offAM);
  fields.Read("offPM", definition.offPM);
  fields.Read("onPM", definition.onPM);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Sun(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  sunDefinition_s definition{};
  ReadType(fields, definition.base, {kSun, kMoon});
  fields.Read("numberOfPhases", definition.numberOfPhases);
  fields.Read("phaseNumber", definition.phaseNumber);
  fields.Read("dailyCyclesPerPhase", definition.dailyCyclesPerPhase);
  fields.Text("textureAssetId", definition.textureAssetId);
  fields.Text("shadingTextureAssetId", definition.shadingTextureAssetId);
  fields.Text("lightingTextureAssetId", definition.lightingTextureAssetId);
  fields.Text("rainLightingTextureAssetId", definition.rainLightingTextureAssetId);
  for (uint32_t i = 0; i < 4; ++i) {
    sunKeyTimeDefinition_s& key = definition.keytime[i];
    fields.Read(Fields::Item("keytime", i, "time"), key.time);
    fields.Read(Fields::Item("keytime", i, "direction"), key.direction);
    fields.Read(Fields::Item("keytime", i, "elevation"), key.elevation);
    fields.Read(Fields::Item("keytime", i, "scale"), key.scale);
    fields.Read(Fields::Item("keytime", i, "glowScale"), key.glowScale);
  }
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Clouds(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cloudsDefinition_s definition{};
  ReadType(fields, definition.base, {kClouds});
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Precipitation(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  precipitationDefinition_s definition{};
  ReadType(fields, definition.base, {kPrecipitation});
  fields.Text("textureAssetId", definition.textureAssetId);
  fields.Read("numberOfParticles", definition.numberOfParticles);
  ReadVec(fields, "boxMinBounds", definition.boxMinBounds);
  ReadVec(fields, "boxMaxBounds", definition.boxMaxBounds);
  fields.Read("fallVelocityMin", definition.fallVelocityMin);
  fields.Read("fallVelocityMax", definition.fallVelocityMax);
  fields.Read("dropletWidth", definition.dropletWidth);
  fields.Text("spotPertAid", definition.spotPertAid);
  fields.Text("spotHlAid", definition.spotHlAid);
  fields.Text("rippleAid", definition.rippleAid);
  fields.Read("camSpotFrequency", definition.camSpotFrequency);
  fields.Read("rippleFrequency", definition.rippleFrequency);
  fields.Read("rippleSizeLand", definition.rippleSizeLand);
  fields.Read("rippleSizeWater", definition.rippleSizeWater);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

// One sky's three tables of the desaturation, from the group of that name.
void ReadSky(Fields& fields, std::string_view sky, desaturateDefinition_s& out) {
  fields.Text(Fields::Item(sky, 0, "colourTex"), out.colourTex);
  fields.Text(Fields::Item(sky, 0, "desaturateScalarTex"), out.desaturateScalarTex);
  fields.Text(Fields::Item(sky, 0, "gainScalarTex"), out.gainScalarTex);
}

bool Desaturation(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  desaturationDefinition_s definition{};
  ReadType(fields, definition.base, {kDesaturation});
  ReadSky(fields, "clearSky", definition.clearSky);
  ReadSky(fields, "cloudySky", definition.cloudySky);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Fog(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  fogDefinition_s definition{};
  ReadType(fields, definition.base, {kFog});
  fields.Text("fogTex", definition.fogTex);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool HeatHaze(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  heatHazeDefinition_s definition{};
  ReadType(fields, definition.base, {kHeatHaze});
  fields.Read("noiseTileX", definition.noiseTileX);
  fields.Read("noiseTileY", definition.noiseTileY);
  fields.Read("scrollXPerSec", definition.scrollXPerSec);
  fields.Read("scrollYPerSec", definition.scrollYPerSec);
  fields.Read("maxAmount", definition.maxAmount);
  fields.Read("minClearTime", definition.minClearTime);
  fields.Read("startTime", definition.startTime);
  fields.Read("endTime", definition.endTime);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Mist(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  mistDefinition_s definition{};
  ReadType(fields, definition.base, {kMist});
  fields.Text("textureAid", definition.textureAid);
  fields.Read("startTime", definition.startTime);
  fields.Read("endMin", definition.endMin);
  fields.Read("endMax", definition.endMax);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool CloudTextured(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  cloudTexturedDefinition_s definition{};
  ReadType(fields, definition.base, {kCloudTextured});
  fields.Text("textureAid", definition.textureAid);
  fields.Text("normalAid", definition.normalAid);
  fields.Read("planeRadius", definition.planeRadius);
  fields.Read("planeHeight", definition.planeHeight);
  fields.Read("tiles", definition.tiles);
  fields.Read("scrollSpeed", definition.scrollSpeed);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool HorizonCloud(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  horizonCloudDefinition_s definition{};
  ReadType(fields, definition.base, {kHorizonCloud});
  fields.Text("textureAid", definition.textureAid);
  fields.Read("distance", definition.distance);
  fields.Read("height", definition.height);
  fields.Read("tileX", definition.tileX);
  fields.Text("lightingAid", definition.lightingAid);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool SingleClouds(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  singleCloudsDefinition_s definition{};
  ReadType(fields, definition.base, {kSingleClouds});
  fields.Text("lightingAid", definition.lightingAid);
  fields.Read("maxClouds", definition.maxClouds);
  for (uint32_t i = 0; i < 3; ++i) {
    fields.Text(Fields::Item("textures", i, "textureAid"), definition.textures[i].textureAid);
    fields.Text(Fields::Item("textures", i, "normalMapAid"), definition.textures[i].normalMapAid);
  }
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Lightning(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  lightningDefinition_s definition{};
  ReadType(fields, definition.base, {kLightning});
  fields.Text("textureAid", definition.textureAid);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

bool Snow(Fields& fields, const LoadRequest&, Loaded& out, std::string* problem) {
  snowDefinition_s definition{};
  ReadType(fields, definition.base, {kSnow});
  fields.Text("textureAssetId", definition.textureAssetId);
  fields.Read("numberOfParticles", definition.numberOfParticles);
  ReadVec(fields, "boxMinBounds", definition.boxMinBounds);
  ReadVec(fields, "boxMaxBounds", definition.boxMaxBounds);
  fields.Read("fallVelocity", definition.fallVelocity);
  fields.Read("settings", definition.settings);
  return fields.Give(std::move(definition), sizeof(definition), out, problem);
}

constexpr MiscKind kKinds[] = {
    {"weather sky ramp", SkyRamp},
    {"weather sky glow", SkyGlow},
    {"weather stars", Stars},
    {"weather sun", Sun},
    {"weather clouds", Clouds},
    {"weather precipitation", Precipitation},
    {"weather desaturation", Desaturation},
    {"weather fog", Fog},
    {"weather heat haze", HeatHaze},
    {"weather mist", Mist},
    {"weather cloud textured", CloudTextured},
    {"weather horizon cloud", HorizonCloud},
    {"weather single clouds", SingleClouds},
    {"weather lightning", Lightning},
    {"weather snow", Snow},
};

}  // namespace

std::span<const MiscKind> MiscKindsWeather() {
  return kKinds;
}

}  // namespace detip::native::assets::misc
