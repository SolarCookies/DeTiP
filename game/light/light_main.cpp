// light_main, native: the scene's point lights: lookups by reference and by order (the main lights first), their
// position, direction and up vector placed on the joint they hang from, their keyframed intensity, the view and
// projection matrices of the spot and projector lights, the light a particle picks up, and a light's save.
//
// Not native: lightMainGetExtraDirectional (its source is a structure not identified yet, read at +1112 and +14824) and
// lightMainDrawRequiredLightShafts (it draws through the GPU layer).

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/anim/anim_types.h"
#include "game/light/light.h"
#include "game/db/db.h"
#include "game/draw/draw.h"
#include "game/light/light_pending.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_serialise.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"
#include "ml/ml_pitch_yaw.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::light {

namespace {

namespace fpu = ml::fpu;

constexpr float kFarPlane = 500.0f;                                          // 0x82161768
constexpr float kRadiusToWidth = 2.0f;                                       // 0x820E6F80

// g_animBindPoseMtx (0x82BF78D0): the identity a light without a joint uses.
constexpr ml::mlMtx44 kBindPoseMatrix = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};

// The lights of a point light list, as a range.
struct LightRange {
  lightMainPointLight_s* first;
  lightMainPointLight_s* last;

  lightMainPointLight_s* begin() const { return first; }
  lightMainPointLight_s* end() const { return last; }
};

LightRange Lights(const ds::dsList_s* list) {
  return {reinterpret_cast<lightMainPointLight_s*>(list->base.get()), reinterpret_cast<lightMainPointLight_s*>(list->top.get())};
}

// The joint matrix a pose holds for a joint: the matrices follow the pose's header.
const ml::mlMtx44* JointMatrix(const anim::animPose_s* pose, int32_t joint) {
  return reinterpret_cast<const ml::mlMtx44*>(pose + 1) + joint;
}

// A light's direction or up vector turned by its joint, then by its basis, then normalised.
void GetPointLightAxis(int32_t ref, ml::mlVec lightMainPointLight_s::* field, ml::mlVec* out) {
  lightMainPointLight_s* light = meGetPointLight(ref);
  if (light == nullptr) {
    return;
  }
  const ml::mlVec& axis = light->*field;
  const int32_t joint = light->jointIndex;
  if (joint >= 0 && light->drawModel != nullptr) {
    const anim::animPose_s* pose = gl::glModelGetPose(light->drawModel);
    *out = TransformVector(axis, *JointMatrix(pose, joint));
  } else {
    *out = axis;
  }
  *out = TransformVector(*out, light->basisMtx);
  ml::mlVecMeNormalize(out);
}

// The length of a light's basis x axis times a distance of the light: its scaled radius or attenuation distance.
float ScaledByBasis(int32_t ref, float lightMainPointLight_s::* field) {
  const lightMainPointLight_s* light = meGetPointLight(ref);
  if (light == nullptr) {
    return 0.0f;
  }
  return light->*field * Length(Row(light->basisMtx, 0));
}

}  // namespace

// lightMainGetWorkspace(): the light workspace, made cleared on first use.
lightMainWorkspace_s* lightMainGetWorkspace() {
  static lightMainWorkspace_s* const workspace = New<lightMainWorkspace_s>();
  return workspace;
}

// lightMainGetFogColour(), GetFogOpacity, GetFogNearDist, GetFogFarDist: the workspace's fog fields (the guest's
// 0x82C3C054, 0x82C3C064, 0x82C3C068 and 0x82C3C06C, written inline by sceneScript2SetupExecute, 0x8226BA78).
ml::mlVec4* lightMainGetFogColour() {
  return &lightMainGetWorkspace()->fogCol;
}

float* lightMainGetFogOpacity() {
  return &lightMainGetWorkspace()->fogOpacity;
}

float* lightMainGetFogNearDist() {
  return &lightMainGetWorkspace()->fogNearDist;
}

float* lightMainGetFogFarDist() {
  return &lightMainGetWorkspace()->fogFarDist;
}

// lightMainGetNumPointLights(): the lights in the scene, 0 without a light list.
int32_t lightMainGetNumPointLights() {
  const ds::dsList_s* list = lightMainGetWorkspace()->pointLightList;
  if (list == nullptr) {
    return 0;
  }
  return static_cast<int32_t>(list->listSize);
}
DETIP_NATIVE(sub_822290E8, lightMainGetNumPointLights);

// lightMainGetNumMainPointLights(): the lights marked main (IDA: rex_lightMainGetMainPointLight, but it counts them).
int32_t lightMainGetNumMainPointLights() {
  int32_t count = 0;
  const ds::dsList_s* list = lightMainGetWorkspace()->pointLightList;
  if (list == nullptr) {
    return 0;
  }
  for (const lightMainPointLight_s& light : Lights(list)) {
    if (light.isMain != 0) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_82229110, lightMainGetNumMainPointLights);

// lightMainGetPointLightType(ref): the light's type, 0 when there is no such light.
int32_t lightMainGetPointLightType(int32_t ref) {
  const lightMainPointLight_s* light = meGetPointLight(ref);
  return light != nullptr ? light->type : 0;
}
DETIP_NATIVE(sub_82229460, lightMainGetPointLightType);

// lightMainGetPointLightPosition(ref, out): the light's position placed on its joint (when it has a posed one), then
// through its basis.
void lightMainGetPointLightPosition(int32_t ref, ml::mlVec* out) {
  lightMainPointLight_s* light = meGetPointLight(ref);
  if (light == nullptr) {
    return;
  }
  const int32_t joint = light->jointIndex;
  model::modelInst_s* model = light->drawModel;
  *out = light->pos;
  if (joint >= 0 && model != nullptr && gl::glModelGetPose(model) != nullptr) {
    *out = TransformPoint(*out, *JointMatrix(gl::glModelGetPose(model), joint));
  }
  *out = TransformPoint(*out, light->basisMtx);
}
DETIP_NATIVE(sub_822294A0, lightMainGetPointLightPosition);

// lightMainGetPointLightDirection(ref, out): the light's direction turned by its joint and basis, normalised.
void lightMainGetPointLightDirection(int32_t ref, ml::mlVec* out) {
  GetPointLightAxis(ref, &lightMainPointLight_s::dir, out);
}
DETIP_NATIVE(sub_82229618, lightMainGetPointLightDirection);

// lightMainGetPointLightOrientationMatrixPtr(ref): the matrix of the joint the light hangs from, or the identity.
const ml::mlMtx44* lightMainGetPointLightOrientationMatrixPtr(int32_t ref) {
  const lightMainPointLight_s* light = meGetPointLight(ref);
  if (light != nullptr) {
    const int32_t joint = light->jointIndex;
    model::modelInst_s* model = light->drawModel;
    if (joint >= 0 && model != nullptr) {
      return JointMatrix(gl::glModelGetPose(model), joint);
    }
  }
  return &kBindPoseMatrix;
}
DETIP_NATIVE(sub_82229758, lightMainGetPointLightOrientationMatrixPtr);

// lightMainGetPointLightUpVector(ref, out): the light's up vector turned by its joint and basis, normalised.
void lightMainGetPointLightUpVector(int32_t ref, ml::mlVec* out) {
  GetPointLightAxis(ref, &lightMainPointLight_s::up, out);
}
DETIP_NATIVE(sub_822297C8, lightMainGetPointLightUpVector);

// lightMainGetPointLightKeyframedIntensity(ref, t): the light's intensity at t seconds into its looping animation,
// lerped between its keyframes; 1 without keyframes or out of range, 0 without the light. The CRT's fmod is exact, so
// std::fmod stands for it.
float lightMainGetPointLightKeyframedIntensity(int32_t ref, float t) {
  const lightMainPointLight_s* light = meGetPointLight(ref);
  if (light == nullptr) {
    return 0.0f;
  }
  const float duration = light->animationDurationSecs;
  float at;
  if (duration > 0.0f) {
    at = static_cast<float>(std::fmod(static_cast<double>(t), static_cast<double>(duration)));
    if (at < 0.0f) {
      return 1.0f;
    }
  } else {
    at = 0.0f;
  }
  const float length = light->animationDurationSecs;
  if (at > length || light->keyframedIntensity == nullptr) {
    return 1.0f;
  }
  const float perStep = 1.0f / light->animationTimestepSecs;
  const int32_t steps = fpu::ConvertToInt32TowardZero(perStep * length);
  const int32_t key = fpu::ConvertToInt32TowardZero(perStep * at);
  int32_t next = key + 1;
  if (!(next < steps)) {
    next = 0;
  }
  const float* keys = light->keyframedIntensity;
  const float from = keys[key];
  const float within = static_cast<float>(std::fmod(static_cast<double>(at), static_cast<double>(light->animationTimestepSecs)));
  const float f = within / light->animationTimestepSecs;
  return (1.0f - f) * from + f * keys[next];
}
DETIP_NATIVE(sub_82229908, lightMainGetPointLightKeyframedIntensity);

// lightMainGetPointLightProjectedTexture(ref): the light's colour texture, null without the light.
db::dbTexture_s* lightMainGetPointLightProjectedTexture(int32_t ref) {
  const lightMainPointLight_s* light = meGetPointLight(ref);
  return light != nullptr ? light->colourTexture.get() : nullptr;
}
DETIP_NATIVE(sub_82229A20, lightMainGetPointLightProjectedTexture);

// lightMainGetPointLightRadius(ref): the light's radius scaled by its basis, 0 without the light.
float lightMainGetPointLightRadius(int32_t ref) {
  return ScaledByBasis(ref, &lightMainPointLight_s::radius);
}
DETIP_NATIVE(sub_82229A60, lightMainGetPointLightRadius);

// lightMainGetPointLightAttenuationDistance(ref): the light's attenuation distance scaled by its basis, 0 without it.
float lightMainGetPointLightAttenuationDistance(int32_t ref) {
  return ScaledByBasis(ref, &lightMainPointLight_s::attenuationDistance);
}
DETIP_NATIVE(sub_82229AD0, lightMainGetPointLightAttenuationDistance);

// lightMainGetSpotViewMatrix(ref, out): the view from the light along its direction with its up vector; the identity
// without the light or with no direction.
void lightMainGetSpotViewMatrix(int32_t ref, ml::mlMtx44* out) {
  ml::mlMtxIdentity(out);
  if (meGetPointLight(ref) == nullptr) {
    return;
  }
  ml::mlVec eye;
  ml::mlVec direction;
  ml::mlVec up;
  lightMainGetPointLightPosition(ref, &eye);
  lightMainGetPointLightDirection(ref, &direction);
  lightMainGetPointLightUpVector(ref, &up);
  const float length = Length(direction);
  if (length == 0.0f) {
    return;
  }
  const ml::mlVec at = eye + direction;
  d3dx::D3DXMatrixLookAtLH(out, &eye, &at, &up);
}
DETIP_NATIVE(sub_82229B40, lightMainGetSpotViewMatrix);

// lightMainGetSpotProjectionMatrix(ref, out): a type 1 light's perspective (its fov, square, 1 to 500), a type 2
// light's orthographic box (twice its radius across), else the identity.
void lightMainGetSpotProjectionMatrix(int32_t ref, ml::mlMtx44* out) {
  ml::mlMtxIdentity(out);
  if (meGetPointLight(ref) == nullptr) {
    return;
  }
  const lightMainPointLight_s* spot = meGetPointLight(ref);
  if (spot != nullptr && spot->type == kLightTypeSpot) {
    const lightMainPointLight_s* again = meGetPointLight(ref);
    const float fov = again != nullptr ? again->fov : 0.0f;
    d3dx::D3DXMatrixPerspectiveFovLH(out, fov, 1.0f, 1.0f, kFarPlane);
    return;
  }
  const lightMainPointLight_s* projector = meGetPointLight(ref);
  if (projector == nullptr || projector->type != kLightTypeProjector) {
    return;
  }
  const float height = lightMainGetPointLightRadius(ref) * kRadiusToWidth;
  const float width = lightMainGetPointLightRadius(ref) * kRadiusToWidth;
  d3dx::D3DXMatrixOrthoLH(out, width, height, 1.0f, kFarPlane);
}
DETIP_NATIVE(sub_82229C18, lightMainGetSpotProjectionMatrix);

// lightMainGetSpotProjectionMatrixForLightShaft(ref, out): as lightMainGetSpotProjectionMatrix, with the far plane
// scaled by the attenuation distance over the radius.
void lightMainGetSpotProjectionMatrixForLightShaft(int32_t ref, ml::mlMtx44* out) {
  ml::mlMtxIdentity(out);
  if (meGetPointLight(ref) == nullptr) {
    return;
  }
  const lightMainPointLight_s* spot = meGetPointLight(ref);
  if (spot != nullptr && spot->type == kLightTypeSpot) {
    const lightMainPointLight_s* again = meGetPointLight(ref);
    const float fov = again != nullptr ? again->fov : 0.0f;
    const float attenuation = lightMainGetPointLightAttenuationDistance(ref);
    const float radius = lightMainGetPointLightRadius(ref);
    d3dx::D3DXMatrixPerspectiveFovLH(out, fov, 1.0f, 1.0f, attenuation / radius * kFarPlane);
    return;
  }
  const lightMainPointLight_s* projector = meGetPointLight(ref);
  if (projector == nullptr || projector->type != kLightTypeProjector) {
    return;
  }
  const float attenuation = lightMainGetPointLightAttenuationDistance(ref);
  const float radius = lightMainGetPointLightRadius(ref);
  const float farPlane = attenuation / radius * kFarPlane;
  const float height = lightMainGetPointLightRadius(ref) * kRadiusToWidth;
  const float width = lightMainGetPointLightRadius(ref) * kRadiusToWidth;
  d3dx::D3DXMatrixOrthoLH(out, width, height, 1.0f, farPlane);
}
DETIP_NATIVE(sub_82229D18, lightMainGetSpotProjectionMatrixForLightShaft);

// lightMainGetMainPointLightRef(index): the reference of the index'th main light, -1 when there are fewer.
int32_t lightMainGetMainPointLightRef(int32_t index) {
  if (lightMainGetNumMainPointLights() <= 0) {
    return -1;
  }
  int32_t seen = 0;
  for (const lightMainPointLight_s& light : Lights(lightMainGetWorkspace()->pointLightList)) {
    if (light.isMain == 0) {
      continue;
    }
    if (seen == index) {
      return light.ref;
    }
    ++seen;
  }
  return -1;
}
DETIP_NATIVE(sub_82229E50, lightMainGetMainPointLightRef);

// lightMainGetOrderedPointLightRef(index): the index'th light with the main lights first, -1 past the last.
int32_t lightMainGetOrderedPointLightRef(int32_t index) {
  if (index < lightMainGetNumMainPointLights()) {
    return lightMainGetMainPointLightRef(index);
  }
  const int32_t other = index - lightMainGetNumMainPointLights();
  const ds::dsList_s* list = lightMainGetWorkspace()->pointLightList;
  const int32_t total = list != nullptr ? static_cast<int32_t>(list->listSize) : 0;
  if (total - lightMainGetNumMainPointLights() <= 0) {
    return -1;
  }
  int32_t seen = 0;
  for (const lightMainPointLight_s& light : Lights(list)) {
    if (light.isMain != 0) {
      continue;
    }
    if (seen == other) {
      return light.ref;
    }
    ++seen;
  }
  return -1;
}
DETIP_NATIVE(sub_82229ED8, lightMainGetOrderedPointLightRef);

// meGetPointLight(ref): the light with the reference, null when there is none.
lightMainPointLight_s* meGetPointLight(int32_t ref) {
  const ds::dsList_s* list = lightMainGetWorkspace()->pointLightList;
  if (list == nullptr) {
    return nullptr;
  }
  for (lightMainPointLight_s& light : Lights(list)) {
    if (light.ref == ref) {
      return &light;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_8222A6F8, meGetPointLight);

// lightParticleColour(position, normal, colourIn, colourOut, ambient): the colour a particle at position takes:
// colourIn times the scene's ambient plus the main directional light (shaded by the normal when there is one, never
// below the ambient share), plus the first main light when the particle is inside its cone, scaled by its attenuation
// and intensity over the distance. The alpha passes through. The original's unused r5 is left out.
void lightParticleColour(const ml::mlVec* position, const ml::mlVec* normal, const ml::mlVec4* colourIn, ml::mlVec4* colourOut, float ambient) {
  const int32_t ref = lightMainGetMainPointLightRef(0);
  const lightMainWorkspace_s* workspace = lightMainGetWorkspace();
  float r = workspace->dirLightCol.x;
  float g = workspace->dirLightCol.y;
  float b = workspace->dirLightCol.z;
  if (normal != nullptr) {
    const ml::mlVec& n = *normal;
    const ml::mlVec& dir = workspace->dirLightDir;
    const float facing = -Dot(n, dir);
    const float shade = std::max(0.0f, facing) * (1.0f - ambient) + ambient;
    r *= shade;
    g *= shade;
    b *= shade;
  }
  float red = workspace->ambientCol.x + r;
  float green = workspace->ambientCol.y + g;
  float blue = workspace->ambientCol.z + b;
  if (ref >= 0) {
    ml::mlVec lightPos;
    ml::mlVec lightDir;
    lightMainGetPointLightPosition(ref, &lightPos);
    lightMainGetPointLightDirection(ref, &lightDir);
    const ml::mlVec& at = *position;
    const ml::mlVec toParticle = at - lightPos;
    const float angle = ml::mlVecAngleBetween(&toParticle, &lightDir);
    float fov = 0.0f;
    const lightMainPointLight_s* light = meGetPointLight(ref);
    if (light != nullptr) {
      fov = light->fov;
    }
    if (angle < fov) {
      const lightMainPointLight_s* again = meGetPointLight(ref);
      // Retail quirk: with the light gone the colour is read from the direction it gave.
      const ml::mlVec colour = again != nullptr ? ml::mlVec{again->col.x, again->col.y, again->col.z} : lightDir;
      const float distance = Length(toParticle);
      const float time = app::appSceneGetLightSecs(app::appSceneGetActiveScene());
      const int32_t mainRef = lightMainGetMainPointLightRef(0);
      const float intensity = lightMainGetPointLightKeyframedIntensity(mainRef, time);
      const float attenuation = lightMainGetPointLightAttenuationDistance(ref);
      const float strength = attenuation * (intensity / distance);
      red += colour.x * strength;
      green += colour.y * strength;
      blue += colour.z * strength;
    }
  }
  const ml::mlVec4& in = *colourIn;
  *colourOut = {in.x * red, in.y * green, in.z * blue, in.w};
}
DETIP_NATIVE(sub_82229FA0, lightParticleColour);

namespace {

constexpr uint32_t kNodeQuat = 1013;  // mlQuat (the colour)
constexpr uint32_t kNodeMtx = 1017;   // mlMtx44

// The light's colour, saved as a quaternion.
int32_t ColourSerialise(serialise::serialiseStream_s* stream, ml::mlVec4* colour) {
  return ml::mlQuat_Serialise(stream, reinterpret_cast<ml::mlQuat*>(colour));
}

}  // namespace

// lightMainPointLight_Serialise(stream, light): a light's save (172 bytes): its type, reference, position, colour,
// radius, joint, model, basis, direction, up vector, field of view, textures, keyframes and their timing, and its
// attenuation distance. Always 1.
int32_t lightMainPointLight_Serialise(serialise::serialiseStream_s* stream, lightMainPointLight_s* light) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(lightMainPointLight_s));
  RWInt(stream, &light->type, "type");
  RWInt(stream, &light->ref, "ref");
  RWStructure(stream, &light->pos, "pos", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &light->col, "col", kNodeQuat, 1, ColourSerialise);
  RWFloat(stream, &light->radius, "radius");
  RWInt(stream, &light->jointIndex, "jointIndex");
  RWPointer(stream, &light->drawModel, "drawModel");
  RWStructure(stream, &light->basisMtx, "basisMtx", kNodeMtx, 1, ml::mlMtx_Serialise);
  RWStructure(stream, &light->dir, "dir", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWStructure(stream, &light->up, "up", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWFloat(stream, &light->fov, "fov");
  RWPointer(stream, &light->colourTexture, "colourTexture");
  RWPointer(stream, &light->noiseTexture, "noiseTexture");
  RWPointer(stream, &light->keyframedIntensity, "keyframedIntensity");
  RWFloat(stream, &light->animationDurationSecs, "animationDurationSecs");
  RWFloat(stream, &light->animationTimestepSecs, "animationTimestepSecs");
  RWFloat(stream, &light->attenuationDistance, "attenuationDistance");
  return 1;
}
DETIP_NATIVE(sub_8222A1A8, lightMainPointLight_Serialise);

namespace {

constexpr float kExtraDirectionalScale = std::bit_cast<float>(0x3ECCCCCDu);  // 0.4, 0x820C9F6C

// The point light of ref in list, or null (the original's inlined search).
lightMainPointLight_s* FindLight(ds::dsList_s* list, int32_t ref) {
  if (list == nullptr) {
    return nullptr;
  }
  uint8_t* const top = list->top;
  for (uint8_t* block = list->base; block < top; block += sizeof(lightMainPointLight_s)) {
    lightMainPointLight_s* const light = reinterpret_cast<lightMainPointLight_s*>(block);
    if (light->ref == ref) {
      return light;
    }
  }
  return nullptr;
}

// One main light's shaft: its intensity now, its view and shaft projection, the frames of its colour and noise
// textures, then the draw when the light has a colour texture. The original also asks for the sun's shadow texture
// (g_sunShadowTex), which it makes at start up and so always has; natively the sun's shadow maps are the renderer's and
// always there too. list is the point light list as the caller last read it, and as this leaves it.
void DrawLightShaft(int32_t ref, ml::mlMtx44* view, ml::mlMtx44* projection, ds::dsList_s*& list) {
  render::TextureRef colour{};
  render::TextureRef noise{};
  bool hasColour = false;
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  const float intensity = lightMainGetPointLightKeyframedIntensity(ref, app::appSceneGetLightSecs(scene));
  lightMainGetSpotViewMatrix(ref, view);
  lightMainGetSpotProjectionMatrixForLightShaft(ref, projection);
  list = lightMainGetWorkspace()->pointLightList;
  if (list != nullptr) {
    const lightMainPointLight_s* const light = FindLight(list, ref);
    if (light != nullptr && light->colourTexture != nullptr) {
      lightMainPointLight_s* const again = meGetPointLight(ref);
      colour = db::dbTextureGetCurrentFrameHeader(again != nullptr ? again->colourTexture.get() : nullptr);
      hasColour = true;
      list = lightMainGetWorkspace()->pointLightList;
    }
    if (list != nullptr) {
      const lightMainPointLight_s* const light2 = FindLight(list, ref);
      if (light2 != nullptr && light2->noiseTexture != nullptr) {
        lightMainPointLight_s* const again = meGetPointLight(ref);
        noise = db::dbTextureGetCurrentFrameHeader(again != nullptr ? again->noiseTexture.get() : nullptr);
        list = lightMainGetWorkspace()->pointLightList;
      }
    }
  }
  (void)noise;
  (void)intensity;
  if (!hasColour) {
    return;
  }
  lightMainGetPointLightAttenuationDistance(ref);
  draw::drawVolumetricLightShaftsDraw(view, projection, &colour);
  list = lightMainGetWorkspace()->pointLightList;
}

}  // namespace

// lightMainDrawRequiredLightShafts(): the light shaft of every main point light that is a spot or a projector. Returns
// the number of main point lights. (The scene's caller passes the scene, which the original does not read.)
int32_t lightMainDrawRequiredLightShafts() {
  ml::mlMtx44 projection;
  ml::mlMtx44 view;
  int32_t count = lightMainGetNumMainPointLights();
  if (count > 0) {
    // The original keeps the list in a register across the loop and reads it again only after a draw.
    ds::dsList_s* list = lightMainGetWorkspace()->pointLightList;
    for (int32_t index = 0; index < count; ++index) {
      const int32_t ref = lightMainGetMainPointLightRef(index);
      const lightMainPointLight_s* const light = FindLight(list, ref);
      if (light != nullptr && (light->type == kLightTypeSpot || light->type == kLightTypeProjector)) {
        DrawLightShaft(ref, &view, &projection, list);
      }
      count = lightMainGetNumMainPointLights();
    }
  }
  return count;
}
DETIP_NATIVE(sub_82229158, lightMainDrawRequiredLightShafts);

// lightMainGetExtraDirectional(source, direction, colour): the extra directional light: the source's direction and its
// colour at 0.4 (alpha kept), or the main directional light's direction and no colour without a source. The direction
// is normalised and turned about y (x and z negated).
void lightMainGetExtraDirectional(const lightExtraDirectionalSource_s* source, ml::mlVec* direction, ml::mlVec4* colour) {
  *colour = {};
  if (source != nullptr) {
    *direction = *lightExtraDirectionalSourceGetDirection(source);
    const ml::mlVec4 from = *lightExtraDirectionalSourceGetColour(source);
    *colour = {from.x * kExtraDirectionalScale, from.y * kExtraDirectionalScale, from.z * kExtraDirectionalScale, from.w};
  } else {
    *direction = lightMainGetWorkspace()->dirLightDir;
  }
  ml::mlVecMeNormalize(direction);
  const float z = direction->z;
  direction->x = -direction->x;
  direction->z = -z;
}
DETIP_NATIVE(sub_82229370, lightMainGetExtraDirectional);

}  // namespace detip::native::light
