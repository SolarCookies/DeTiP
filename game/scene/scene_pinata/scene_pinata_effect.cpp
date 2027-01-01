// scene_pinata_effect, native: the pinata garden's water effects: ripples in the water and dust rings on land, the
// ripple an animal makes as it moves, and the water splash.

#include "game/scene/scene_region.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/asset/asset.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_region_pending.h"
#include "game/scene/scene_types.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rotate.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kLowestFloor = std::bit_cast<float>(0xC03CCCCDu);     // 0x821611F0, -2.95
constexpr float kAboveFloor = std::bit_cast<float>(0x3DCCCCCDu);      // 0x8215C720, 0.1

// The garden's background (pinatabgInst_s, objDefId_e 23), which holds its diggable surface.
constexpr uint32_t kObjDefPinataBg = 23;

// The garden region's kind, whose box bounds the garden when it has no diggable surface.
constexpr uint32_t kRegionGarden = 2;

// The diggable surface's vertex grid runs 0 to 128 on both axes.
constexpr int32_t kSurfaceVertexMax = 128;

// meGetRandomSpotInFrontOfCamera: a spot ahead of the camera, its yaw spread by up to 1.6 radians around the view and
// its distance up to 120.
constexpr float kSpotYawSpread = std::bit_cast<float>(0x3FCCCCCDu);  // 0x821613F8, 1.6
constexpr float kSpotDistance = std::bit_cast<float>(0x42F00000u);   // 0x821613FC, 120
constexpr float kSpotYawHalf = std::bit_cast<float>(0x3F4CCCCDu);    // 0x8204CCD0, 0.8

// scenePinataEffectCreateRipple: a ripple in water (the ground below the lowest floor) or a dust ring on land.
constexpr uint32_t kWaterRippleAlpha = 170;
constexpr float kWaterRippleGrowth = std::bit_cast<float>(0x41200000u);      // 0x8210A9F4, 10
constexpr float kWaterRippleSpreadRange = std::bit_cast<float>(0x3E99999Au); // 0x8210AA10, 0.3
constexpr float kWaterRippleSpreadBase = std::bit_cast<float>(0x3F333333u);  // 0x8204E438, 0.7
constexpr uint32_t kLandRippleAlpha = 255;
constexpr float kLandRippleGrowth = std::bit_cast<float>(0x41A00000u);       // 0x8215C718, 20
constexpr float kLandRippleSpreadRange = std::bit_cast<float>(0x3D4CCCD0u);  // 0x82161C28, 0.05
constexpr float kLandRippleSpreadBase = std::bit_cast<float>(0x3E800000u);   // 0x8212F904, 0.25

// scenePinataEffectCreateRippleFromAnimal: the ripple an animal makes, larger the faster it moves.
constexpr uint32_t kAnimalRippleAlpha = 150;
constexpr float kAnimalFastSpeed = std::bit_cast<float>(0x41E00000u);       // 0x82161C24, 28
constexpr float kAnimalFastBoost = std::bit_cast<float>(0x3FA66666u);       // 0x821300B0, 1.3
constexpr float kAnimalFastSpread = std::bit_cast<float>(0x40200000u);      // 0x820E75DC, 2.5
constexpr float kAnimalSpread = std::bit_cast<float>(0x40000000u);          // 0x820E6F80, 2
constexpr float kAnimalGrowth = std::bit_cast<float>(0x40E00000u);          // 0x82161188, 7
constexpr float kAnimalSizePerSpeed = std::bit_cast<float>(0x3E4CCCCDu);    // 0x820C92DC, 0.2
constexpr float kAnimalRippleDone = std::bit_cast<float>(0x3F19999Au);      // 0x820CC430, 0.6

// meCreateRipple: the perturbation effect's fixed settings: stronger the nearer the camera (25 / distance, at most 1,
// times 0.05), fading over its last 0.4, no velocity or gravity, square, white at the alpha given.
constexpr float kRippleNearDistance = std::bit_cast<float>(0x41C80000u);  // 0x8212D030, 25
constexpr float kRippleFadeFraction = std::bit_cast<float>(0x3ECCCCCDu);  // 0x820C9F6C, 0.4
constexpr float kRippleStrength = std::bit_cast<float>(0x3D4CCCCDu);      // 0x820CC434, 0.05
constexpr uint32_t kRippleWhite = 0xFFFFFF00u;                            // r, g, b, a bytes

// scenePinataEffectCreateWaterSplash: its effects' names, the bytes of an aid's text and the ripple's size.
constexpr const char* kNameWaterSplash = "watersplash";          // 0x82123B04
constexpr const char* kNameWaterSplashMist = "watersplashmist";  // 0x8213CA54
constexpr const char* kNameRippleTexture = "rippletexture";      // 0x8213CA64
constexpr uint32_t kAidTextSize = 128;
constexpr float kSplashRippleScale = 5.0f;  // 0x820E6E90

// The zero rotation the splash is placed with (0x8211A2EC).
constexpr ml::mlRot_s kZeroRotation = {0.0f, 0.0f, 0.0f};

// The garden of a scene.
garden::gardenMain_s* GardenMain(const app::appScene_s* scene) {
  return scene->game->garden;
}

// The garden's diggable surface: its scene's background's, null when the scene has no background or another kind.
diggablesurface::diggablesurfaceInst_s* GardenSurface(const garden::gardenMain_s* gardenMain) {
  const avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(gardenMain));
  if (background == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<const obj::objInst_s*>(background)->defId == kObjDefPinataBg ? avatar::avatarInstGetDiggableSurface(background) : nullptr;
}

// The garden's bounds on the ground: the surface's corner vertices, or the garden region's box without a surface (left
// as they were when it has none).
void GardenBounds(const garden::gardenMain_s* gardenMain, const diggablesurface::diggablesurfaceInst_s* surface, ml::mlVec* min, ml::mlVec* max) {
  if (surface != nullptr) {
    diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, 0, 0, min);
    diggablesurface::diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, kSurfaceVertexMax, kSurfaceVertexMax, max);
    return;
  }
  sceneRegionGetBoundingBoxXZ(&garden::gardenMainGetScene(gardenMain)->region, kRegionGarden, min, max);
}

// Whether x and z lie in the box, tested as the original does (x first, each lower bound then the upper).
bool InsideXZ(float x, float z, const ml::mlVec& min, const ml::mlVec& max) {
  if (x < min.x || !(x < max.x)) {
    return false;
  }
  return !(z < min.z) && z < max.z;
}

// The main camera's position, the origin without a camera.
ml::mlVec CameraPosition() {
  const cam::camVirt_s* const virtCam = cam::camMainGetWorkspace()->virtCam;
  if (virtCam == nullptr) {
    return ml::mlVec{0.0f, 0.0f, 0.0f};
  }
  return virtCam->pos;
}

}  // namespace

// meClampPosToFloor(surface, pos): pos put 0.1 above the diggable surface's height there, never below -2.95; whether
// the height was below that (the spot is in water).
int32_t meClampPosToFloor(const diggablesurface::diggablesurfaceInst_s* surface, ml::mlVec* pos) {
  const float height = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, pos);
  int32_t clamped;
  if (height < kLowestFloor) {
    pos->y = kLowestFloor;
    clamped = 1;
  } else {
    pos->y = height;
    clamped = 0;
  }
  pos->y += kAboveFloor;
  return clamped;
}
DETIP_NATIVE(sub_8253DC80, meClampPosToFloor);

// meGetRandomSpotInFrontOfCamera(out): a random spot ahead of the main camera on its view's yaw, spread up to 0.8
// radians either side, and up to 120 away, nearer more often (the distance scales by 1 - r * r).
void meGetRandomSpotInFrontOfCamera(ml::mlVec* out) {
  const ml::mlVec camera = CameraPosition();
  const cam::camMainWorkspace_s* const workspace = cam::camMainGetWorkspace();
  const ml::mlVec direction = workspace->dirVec;
  const float near = ml::RandomUnit();
  float yaw;
  ml::mlVecGetYaw(&direction, &yaw);
  const float spread = ml::RandomUnit();
  const float distance = (1.0f - near * near) * kSpotDistance;
  const float spotYaw = yaw + spread * kSpotYawSpread - kSpotYawHalf;
  ml::mlVecAddYawDist(out, &camera, spotYaw, distance);
}
DETIP_NATIVE(sub_8253DD98, meGetRandomSpotInFrontOfCamera);

// meCreateRipple(scene, aid, pos, owner, alpha, size, growth, spread): a perturbation effect of the texture the aid
// string names at pos, white at the alpha given, following the owner, stronger the nearer the camera. spread is its
// lifetime. The original takes three more register arguments here that it never reads; they are left out.
void meCreateRipple(app::appScene_s* scene, const char* aid, const ml::mlVec* pos, avatar::avatarInst_s* owner, uint32_t alpha, float size, float growth, float spread) {
  db::dbTexture_s* const texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
  const uint32_t colour = kRippleWhite | (alpha & 0xFFu);
  const ml::mlVec camera = CameraPosition();
  const float squared = DistanceSq(camera, *pos);
  const float nearness = kRippleNearDistance / std::sqrt(squared);
  void* const memory = Allocate(sizeof(fx::effectPerturbation));
  if (memory == nullptr) {
    return;
  }
  const float strength = std::min(nearness, 1.0f) * kRippleStrength;
  fx::effectPerturbation__effectPerturbation(static_cast<fx::effectPerturbation*>(memory), scene, 0, pos, texture, nullptr, strength, size, growth, spread, kRippleFadeFraction, nullptr, 0.0f, 1.0f, colour, colour, owner, 0.0f);
}
DETIP_NATIVE(sub_8253DB38, meCreateRipple);

// scenePinataEffectCreateRipple(scene, position, aid, sizeLand, sizeWater): a ripple at position (a random spot ahead of
// the camera when it is null) inside the garden: in water where the ground lies below the lowest floor, else a dust
// ring. Without a diggable surface the ring sits at height 0.
void scenePinataEffectCreateRipple(app::appScene_s* scene, const ml::mlVec* position, const char* aid, float sizeLand, float sizeWater) {
  garden::gardenMain_s* const gardenMain = GardenMain(scene);
  const diggablesurface::diggablesurfaceInst_s* const surface = GardenSurface(gardenMain);
  ml::mlVec spot;
  float x;
  float z;
  if (position != nullptr) {
    x = position->x;
    z = position->z;
    spot = {x, position->y, z};
  } else {
    meGetRandomSpotInFrontOfCamera(&spot);
    z = spot.z;
    x = spot.x;
  }
  ml::mlVec min{};
  ml::mlVec max{};
  GardenBounds(gardenMain, surface, &min, &max);
  if (!InsideXZ(x, z, min, max)) {
    return;
  }
  bool water = false;
  if (surface != nullptr) {
    water = meClampPosToFloor(surface, &spot) != 0;
  } else {
    spot.y = 0.0f;
  }
  const float size = water ? sizeWater : sizeLand;
  const float random = ml::RandomUnit();
  const float spread = water ? random * kWaterRippleSpreadRange + kWaterRippleSpreadBase : random * kLandRippleSpreadRange + kLandRippleSpreadBase;
  const float growth = water ? kWaterRippleGrowth : kLandRippleGrowth;
  const uint32_t alpha = water ? kWaterRippleAlpha : kLandRippleAlpha;
  meCreateRipple(scene, aid, &spot, nullptr, alpha, size, growth, spread);
}
DETIP_NATIVE(sub_8253D768, scenePinataEffectCreateRipple);

// scenePinataEffectCreateRippleFromAnimal(avatar, aid): the ripple of an animal inside the garden (at the lowest floor
// without a diggable surface), sized by its gait's speed times its model scale and its scale (a third larger and wider
// past 28); 0.6 when made, 1 when the animal is outside the garden.
float scenePinataEffectCreateRippleFromAnimal(avatar::avatarInst_s* avatar, const char* aid) {
  app::appScene_s* const scene = avatar::avatarInstGetScene(avatar);
  garden::gardenMain_s* const gardenMain = GardenMain(scene);
  const diggablesurface::diggablesurfaceInst_s* const surface = GardenSurface(gardenMain);
  ml::mlVec spot;
  avatar::avatarPosGet(avatar, &spot);
  ml::mlVec min{};
  ml::mlVec max{};
  GardenBounds(gardenMain, surface, &min, &max);
  if (!InsideXZ(spot.x, spot.z, min, max)) {
    return 1.0f;
  }
  if (surface != nullptr) {
    meClampPosToFloor(surface, &spot);
  } else {
    spot.y = kLowestFloor;
  }
  float speed = 0.0f;
  float spread = kAnimalSpread;
  const db::dbModel_s* const model = avatar::avatarInstGetDbModel(avatar);
  if (model != nullptr) {
    const float* const gaitSpeed = db::dbModelGetGaitSpeed(model);
    if (gaitSpeed != nullptr) {
      const float scaled = *gaitSpeed * avatar::avatarInstGetModelScaleZ(avatar);
      speed = std::fabs(scaled * avatar::avatarInstGetScale(avatar)->z);
      if (speed > kAnimalFastSpeed) {
        spread = kAnimalFastSpread;
        speed *= kAnimalFastBoost;
      }
    }
  }
  meCreateRipple(scene, aid, &spot, avatar, kAnimalRippleAlpha, speed * kAnimalSizePerSpeed, kAnimalGrowth, spread);
  return kAnimalRippleDone;
}
DETIP_NATIVE(sub_8253D978, scenePinataEffectCreateRippleFromAnimal);

// scenePinataEffectCreateWaterSplash(scene, pos, size): the water splash and its mist at pos, and a ripple five times
// the size around it.
void scenePinataEffectCreateWaterSplash(app::appScene_s* scene, const ml::mlVec* pos, float size) {
  uint8_t mist[kSceneScriptAidSize];
  uint8_t splash[kSceneScriptAidSize];
  char ripple[kAidTextSize];
  game::gameAssetRefGetAid(kNameWaterSplash, splash);
  game::gameAssetRefGetAid(kNameWaterSplashMist, mist);
  game::gameAssetRefGetAidString(kNameRippleTexture, ripple);
  support::supportFxNextGenQuickPosRotScale(scene, splash, pos, &kZeroRotation, size);
  support::supportFxNextGenQuickPosRotScale(scene, mist, pos, &kZeroRotation, size);
  const float rippleSize = size * kSplashRippleScale;
  scenePinataEffectCreateRipple(scene, pos, ripple, rippleSize, rippleSize);
}
DETIP_NATIVE(sub_8253DCE8, scenePinataEffectCreateWaterSplash);

}  // namespace detip::native::scene
