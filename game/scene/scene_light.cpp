// scene_light, native: the scene's lighting: its default colours, sun direction and fog, its point lights (the light
// module's lights, kept in a list and found by their reference), and the workspace's serialiser.

#include "game/scene/scene_control.h"

#include <bit>

#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/light/light_types.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/serialise/serialise.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "core/native.h"

namespace detip::native::scene {

namespace {

constexpr float kOneOver255 = std::bit_cast<float>(0x3B808081u);         // 0x82161114
constexpr float kPointLightRadius = 10.0f;                               // 0x8210A9F4
constexpr int32_t kPointLightsGrowBy = 12;

// The serialise tree's node type of a colour (saved as a quaternion).
constexpr uint32_t kNodeColour = 1013;

// The default lighting (constant data at 0x82BEFD50): the ambient, model ambient and sun colours as bytes, the sun's
// pitch and yaw in degrees, the fog's near and far distances and opacity, and the fog colour.
struct sceneLightDefaults_s {
  uint8_t ambient[4];
  uint8_t modelAmbient[4];
  uint8_t directional[4];
  float pitch;
  float yaw;
  float fog[3];
  uint8_t fogColour[4];
};

constexpr sceneLightDefaults_s kDefaults = {
    {0xC0, 0xC0, 0xC0, 0x00},
    {0xC0, 0xC0, 0xC0, 0x00},
    {0xC0, 0xC0, 0xC0, 0x00},
    -45.0f,
    135.0f,
    {0.0f, 600.0f, 0.0f},
    {0xFF, 0xFF, 0xFF, 0x00},
};

// A byte colour channel as a float in 0..1, the way the original converts it.
float Channel(uint8_t value) {
  return static_cast<float>(value) * kOneOver255;
}

// A colour from its four bytes.
ml::mlVec4 Colour(const uint8_t (&bytes)[4]) {
  return {Channel(bytes[0]), Channel(bytes[1]), Channel(bytes[2]), Channel(bytes[3])};
}

// The point light of ref in the list, null for none.
light::lightMainPointLight_s* FindPointLight(const ds::dsList_s* list, int32_t ref) {
  light::lightMainPointLight_s* const end = reinterpret_cast<light::lightMainPointLight_s*>(list->top.get());
  for (light::lightMainPointLight_s* light = reinterpret_cast<light::lightMainPointLight_s*>(list->base.get()); light < end; ++light) {
    if (light->ref == ref) {
      return light;
    }
  }
  return nullptr;
}

// A colour saved as a quaternion.
int32_t ColourSerialise(serialise::serialiseStream_s* stream, ml::mlVec4* colour) {
  return ml::mlQuat_Serialise(stream, reinterpret_cast<ml::mlQuat*>(colour));
}

// A block of the workspace (ambient, modelAmbient, directional, fog): a begin, its members, and an end whose result is
// not checked; a failed begin fails it.
template <typename T, typename Body>
void SubStructure(serialise::serialiseStream_s* stream, T* member, const char* name, Body body) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, member, name, serialise::kNodeSubStructure, 0) != 0) {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(T));
    body();
    serialise::serialiseStreamRW_EndStructureX2(stream);
    return;
  }
  serialise::serialiseStreamRW_Failed(stream, member, sizeof(T));
}

}  // namespace

// sceneLightInit(lightWorkspace): the default colours, sun direction and fog, no cube fog, and an empty point light
// list. The list is cleared before the test that would free an old one, so an old list is never freed (as the
// original does).
void sceneLightInit(sceneLightWorkspace_s* lightWorkspace) {
  lightWorkspace->pointLights = nullptr;
  lightWorkspace->ambient.colour = Colour(kDefaults.ambient);
  lightWorkspace->modelAmbient.colour = Colour(kDefaults.modelAmbient);
  lightWorkspace->directional.colour = Colour(kDefaults.directional);
  const float yaw = kDefaults.yaw * ml::kDegreesToRadians;
  const float pitch = -kDefaults.pitch * ml::kDegreesToRadians;
  ml::mlVec* const sun = &lightWorkspace->directional.dir;
  *sun = {};
  ml::mlVecFromPitchYawRad(sun, pitch, yaw, 1.0f);
  ml::mlVecMeNormalize(sun);
  lightWorkspace->fog.colour = Colour(kDefaults.fogColour);
  lightWorkspace->fog.opacity = kDefaults.fog[2];
  ds::dsList_s* const lights = lightWorkspace->pointLights;
  lightWorkspace->fog.nearDist = kDefaults.fog[0];
  lightWorkspace->enableCubeFog = 0;
  lightWorkspace->fog.farDist = kDefaults.fog[1];
  if (lights != nullptr) {
    gl::glMemFree(lights);
  }
  lightWorkspace->pointLights = ds::dsListAllocX(static_cast<int32_t>(sizeof(light::lightMainPointLight_s)), kPointLightsGrowBy);
  lightWorkspace->curRef = 0;
  lightWorkspace->valid = 1;
}
DETIP_NATIVE(sub_8225F0D0, sceneLightInit);

// sceneLightInsertPointLight(lightWorkspace): a new point light at the origin with no colour, an identity basis, a
// radius of 10 and no joint, model, textures or keyframes, enabled. Its reference, -1 without a list.
int32_t sceneLightInsertPointLight(sceneLightWorkspace_s* lightWorkspace) {
  if (lightWorkspace->pointLights == nullptr) {
    return -1;
  }
  light::lightMainPointLight_s* const light = static_cast<light::lightMainPointLight_s*>(ds::dsListInsert(&lightWorkspace->pointLights));
  light->pos = {};
  ml::mlMtxIdentity(&light->basisMtx);
  light->col = {};
  light->jointIndex = -1;
  light->ref = lightWorkspace->curRef;
  light->drawModel = nullptr;
  light->radius = kPointLightRadius;
  light->type = 0;
  light->colourTexture = nullptr;
  light->noiseTexture = nullptr;
  light->keyframedIntensity = nullptr;
  light->enabled = 1;
  light->isMain = 0;
  ++lightWorkspace->curRef;
  return light->ref;
}
DETIP_NATIVE(sub_8225F388, sceneLightInsertPointLight);

// sceneLightRemovePointLight(lightWorkspace, ref): the point light of ref taken out of the list; 1 when there was one.
int32_t sceneLightRemovePointLight(const sceneLightWorkspace_s* lightWorkspace, int32_t ref) {
  ds::dsList_s* const list = lightWorkspace->pointLights;
  if (list == nullptr) {
    return 0;
  }
  light::lightMainPointLight_s* const light = FindPointLight(list, ref);
  if (light == nullptr) {
    return 0;
  }
  ds::dsListRemoveBlock(list, light);
  return 1;
}
DETIP_NATIVE(sub_8225F458, sceneLightRemovePointLight);

// sceneLightSetPointLightPosition(lightWorkspace, ref, pos): the point light of ref moved to pos. Nothing without a
// workspace, list or light.
void sceneLightSetPointLightPosition(const sceneLightWorkspace_s* lightWorkspace, int32_t ref, const ml::mlVec* pos) {
  if (lightWorkspace == nullptr || lightWorkspace->pointLights == nullptr) {
    return;
  }
  light::lightMainPointLight_s* const light = FindPointLight(lightWorkspace->pointLights, ref);
  if (light == nullptr) {
    return;
  }
  light->pos = *pos;
}
DETIP_NATIVE(sub_8225F4D0, sceneLightSetPointLightPosition);

// sceneLightWorkspace_Serialise(stream, toBeSerialised): the scene's lighting: ambient (colour), modelAmbient (colour),
// directional (colour, dir), blueShiftScalar, fog (nearDist, farDist, opacity, colour), enableCubeFog, curRef. The
// blocks' ends are not checked; a block or member is cleared when a read of it fails. Always 1.
int32_t sceneLightWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneLightWorkspace_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(sceneLightWorkspace_s));
  sceneLightColour_s* const ambient = &toBeSerialised->ambient;
  SubStructure(stream, ambient, "ambient", [&] {
    RWStructure(stream, &ambient->colour, "colour", kNodeColour, 1, ColourSerialise);
  });
  sceneLightColour_s* const modelAmbient = &toBeSerialised->modelAmbient;
  SubStructure(stream, modelAmbient, "modelAmbient", [&] {
    RWStructure(stream, &modelAmbient->colour, "colour", kNodeColour, 1, ColourSerialise);
  });
  sceneLightDirectional_s* const directional = &toBeSerialised->directional;
  SubStructure(stream, directional, "directional", [&] {
    RWStructure(stream, &directional->colour, "colour", kNodeColour, 1, ColourSerialise);
    RWStructure(stream, &directional->dir, "dir", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  });
  RWFloat(stream, &toBeSerialised->blueShiftScalar, "blueShiftScalar");
  sceneLightFog_s* const fog = &toBeSerialised->fog;
  SubStructure(stream, fog, "fog", [&] {
    RWFloat(stream, &fog->nearDist, "nearDist");
    RWFloat(stream, &fog->farDist, "farDist");
    RWFloat(stream, &fog->opacity, "opacity");
    RWStructure(stream, &fog->colour, "colour", kNodeColour, 1, ColourSerialise);
  });
  RWBool(stream, &toBeSerialised->enableCubeFog, "enableCubeFog");
  RWInt(stream, &toBeSerialised->curRef, "curRef");
  return 1;
}
DETIP_NATIVE(sub_8225F530, sceneLightWorkspace_Serialise);

}  // namespace detip::native::scene
