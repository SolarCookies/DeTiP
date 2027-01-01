// fx_nextgen_dynamics, native: a particle's dynamics: its spin, its step each tick (gravity, drag, facing its
// velocity), the hit tests against the garden ground and the camera plane, and the bounce off what it hit; and an
// emitter's life cycle: made in a slot, given its particle program, freed; and the emitter's draw state.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_draw.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/hit/hit_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_isect.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rot.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr float kSpinEpsilon = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0
constexpr ml::mlRot_s kZeroRot{0.0f, 0.0f, 0.0f};                  // zeroRot, 0x8211A2EC

// The surfaces the ground tests hit.
constexpr uint32_t kHitMaskGround = 0x1000C;

// The plane in view space particles bounce off (the guest's 0x82BF7944, read only here) and its distance.
constexpr ml::mlVec kCameraPlaneNormal{0.0f, 0.0f, -1.0f};
constexpr float kCameraPlaneDistance = 5.0f;  // 0x820E6E90

constexpr int32_t kHitCountdownMiss = 3;
constexpr int32_t kWrapCountdown = 6;
constexpr uint32_t kRenderTypeDefault = kRenderTriangle;

}  // namespace

// The last hit a particle's dynamics found (the guest's 0x82C3AEF4), made cleared on first use.
fxNextGenLastHit_s* fxNextGenGetLastHit() {
  static fxNextGenLastHit_s* const lastHit = New<fxNextGenLastHit_s>();
  return lastHit;
}

// fxNextGenDynamicsSetSpin(dynamics, spin): the spin set, and the spinning flag kept to whether it is not near zero.
void fxNextGenDynamicsSetSpin(fxNextGenDynamics_s* dynamics, const ml::mlRot_s* spin) {
  dynamics->spin = *spin;
  const bool still = ml::mlRotIsNear(spin, &kZeroRot, kSpinEpsilon);
  const uint32_t flags = dynamics->flags;
  dynamics->flags = still ? (flags & ~kDynamicsSpinning) : (flags | kDynamicsSpinning);
}
DETIP_NATIVE(sub_82219FC8, fxNextGenDynamicsSetSpin);

// meTestHitOnModels(from, to, mask, ignore, flags, scene, radius): the move from `from` to `to` tested against the
// garden's diggable ground, as a point or, with a radius, a sphere. A hit's normal, surface byte and flags go to the
// last hit. Returns nonzero on a hit. The mask, ignore mask and flags the caller passes are not read: the original
// was built with the ground mask 0x1000C.
uint32_t meTestHitOnModels(const ml::mlVec* from, ml::mlVec* to, [[maybe_unused]] uint32_t mask, [[maybe_unused]] uint32_t ignore, [[maybe_unused]] uint32_t flags, app::appScene_s* scene, float radius) {
  int32_t found = 0;
  scene::sceneObjHitWorkspace_s* hits = scene::sceneObjHitLock(app::appSceneGetObjHits(scene));
  const diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(scene);
  if (surface != nullptr) {
    hit::HitResult_s hit;
    if (radius == 0.0f) {
      found = diggablesurface::diggablesurfaceHitsTestMovingPoint(surface, from, to, kHitMaskGround, 0, &hit);
    } else {
      found = diggablesurface::diggablesurfaceHitsTestMovingSphere(surface, from, to, radius, kHitMaskGround, 0, &hit);
    }
    if (found != 0) {
      fxNextGenLastHit_s* last = fxNextGenGetLastHit();
      last->normal = hit.normal;
      last->surface = hit.surfaceType;
      last->surfaceFlags = hit.surfaceMask;
    }
  }
  scene::sceneObjHitUnlock(hits);
  return static_cast<uint32_t>(found);
}
DETIP_NATIVE(sub_82219938, meTestHitOnModels);

// fxNextGenDynamicsBounce(dynamics): the velocity bounced off the last hit's normal: scaled by the restitution when
// the surface asks for it, and the spin either kicked to a random one or damped.
void fxNextGenDynamicsBounce(fxNextGenDynamics_s* dynamics) {
  const fxNextGenLastHit_s* last = fxNextGenGetLastHit();
  if ((last->surfaceFlags & kHitBounces) != 0) {
    const float keep = dynamics->restitution;
    dynamics->velocity *= keep;
  }
  if ((dynamics->flags & kDynamicsRandomSpin) != 0) {
    // A random spin in [-s, s] about each axis, s half the sum of the old spin's angles.
    const float high = (dynamics->spin.r + dynamics->spin.y + dynamics->spin.p) * 0.5f;
    const float low = -high;
    const float p = RandomUnit();
    dynamics->spin.p = low + (high - low) * p;
    const float y = RandomUnit();
    dynamics->spin.y = low + (high - low) * y;
    const float range = high - low;
    const float r = RandomUnit();
    dynamics->flags |= kDynamicsSpinning;
    dynamics->spin.r = low + range * r;
  } else {
    const float keep = dynamics->spinKeep;
    dynamics->spin = {keep * dynamics->spin.p, keep * dynamics->spin.y, keep * dynamics->spin.r};
  }
  // v - 2 (v . n) n
  dynamics->velocity -= last->normal * (2.0f * Dot(dynamics->velocity, last->normal));
}
DETIP_NATIVE(sub_82219A58, fxNextGenDynamicsBounce);

// fxNextGenDynamicsTick(scene, dynamics, result, particle, dt): the particle moved by its velocity. Every few ticks
// the move is tested against the camera plane and the ground; a hit counts on the particle and its response (meOnHit)
// goes to result. Then it turns to face its velocity, spins, falls and slows. Returns nonzero when the move hit
// something; 0 at once for stopped dynamics. The original's hit callback is meProcessHit, which the compiler resolved
// (its null test stays in the guest code), and its r6 is not read.
uint32_t fxNextGenDynamicsTick(app::appScene_s* scene, fxNextGenDynamics_s* dynamics, uint32_t* result, fxNextGenParticle_s* particle, float dt) {
  if (dynamics->stopped != 0) {
    return 0;
  }
  fxNextGenLastHit_s* last = fxNextGenGetLastHit();
  ml::mlVec& velocity = dynamics->velocity;
  const ml::mlVec step = velocity * dt;
  const int32_t countdown = dynamics->hitCountdown - 1;
  dynamics->hitCountdown = countdown;
  ml::mlVec next = dynamics->pos + step;

  if (countdown > 0) {
    last->kind = kHitNone;
  } else {
    bool hit = false;
    if ((dynamics->flags & kDynamicsTestCamera) != 0 && meTestHitOnCamera(&dynamics->prevPos, &next, &last->normal) != 0) {
      dynamics->misses = 0;
      last->kind = kHitCamera;
      last->surface = 0;
      hit = true;
    } else {
      const uint32_t flags = dynamics->flags;
      if ((flags & kDynamicsTestGround) != 0) {
        const float radius = dynamics->size * dynamics->radius;
        if (meTestHitOnModels(&dynamics->prevPos, &next, kHitMaskGround, 0, flags & kDynamicsGroundFlag, scene, radius) != 0) {
          if (dynamics->misses == 0) {
            dynamics->stopped = 1;
          }
          last->kind = kHitGround;
          dynamics->misses = 0;
          hit = true;
        }
      }
    }
    if (hit) {
      // The position taken, the hit processed, the previous position moved on.
      dynamics->pos = next;
      meProcessHit(scene, particle, result);
      dynamics->prevPos = next;
    } else {
      const uint8_t misses = dynamics->misses;
      dynamics->hitCountdown = kHitCountdownMiss;
      last->kind = kHitNone;
      dynamics->misses = static_cast<uint8_t>(misses + 1);
      dynamics->prevPos = next;
    }
  }

  dynamics->pos = next;
  float angle;
  if ((dynamics->flags & kDynamicsFacePitch) != 0) {
    if (ml::mlVecGetPitch(&velocity, &angle)) {
      dynamics->rot.p = angle - ml::kHalfPi;
    }
    dynamics->rot.r = 0.0f;
  }
  if ((dynamics->flags & kDynamicsFaceYaw) != 0 && ml::mlVecGetYaw(&velocity, &angle)) {
    dynamics->rot.y = angle;
  }
  if ((dynamics->flags & kDynamicsSpinning) != 0) {
    const float p = dynamics->rot.p;
    const float y = dynamics->rot.y;
    const float r = dynamics->rot.r;
    dynamics->rot = {p + dynamics->spin.p * dt, y + dynamics->spin.y * dt, r + dynamics->spin.r * dt};
  }
  const int32_t wrap = dynamics->wrapCountdown;
  dynamics->wrapCountdown = wrap - 1;
  if (wrap <= 0) {
    ml::mlRotWrap(&dynamics->rot);
    dynamics->wrapCountdown = kWrapCountdown;
  }
  const uint32_t flags = dynamics->flags;
  velocity.y += dynamics->gravity * dt;
  if ((flags & kDynamicsDrag) != 0) {
    // The share kept is 1 - min(drag * dt, 1) (fsel, so a NaN takes the product).
    const float slow = dynamics->drag * dt;
    const float taken = std::min(slow, 1.0f);
    const float keep = 1.0f - taken;
    velocity *= keep;
  }
  return last->kind != kHitNone ? 1u : 0u;
}
DETIP_NATIVE(sub_82219C98, fxNextGenDynamicsTick);

// meTestHitOnCamera(from, to, normalOut): the move from `from` to `to`, in view space, tested against a plane in front
// of the camera. On a hit `to` is pulled back to where the move crosses it and, when asked, normalOut takes the plane's
// normal put through the view matrix. Returns 1 on a hit. The original's fourth argument is not read.
uint32_t meTestHitOnCamera(const ml::mlVec* from, ml::mlVec* to, ml::mlVec* normalOut) {
  const ml::mlMtx44& view = cam::camMainGetWorkspace()->viewMtx;
  const ml::mlVec start = TransformPoint(*from, view);
  const ml::mlVec delta = TransformPoint(*to, view) - start;
  float t;
  if (!ml::mlRayHitPlane(&kCameraPlaneNormal, kCameraPlaneDistance, &start, &delta, &t)) {
    return 0;
  }
  *to = Lerp(*from, *to, t);
  if (normalOut != nullptr) {
    *normalOut = TransformPoint(kCameraPlaneNormal, view);
  }
  return 1;
}
DETIP_NATIVE(sub_8228B078, meTestHitOnCamera);

// supportProjectSphereToScreenRect(viewport, outMax, outMin, centre, radius, aspect, focal): a view space sphere
// projected to a screen rectangle, centred in the viewport (x, y, width, height). Returns 1 when the rectangle lies
// strictly inside the viewport. The original's r3, r4 and r6 are not read.
uint32_t supportProjectSphereToScreenRect(const cam::camViewport_s* viewport, ml::mlVec2* outMax, ml::mlVec2* outMin, const ml::mlVec* centre, float radius, float aspect, float focal) {
  const int32_t left = viewport->x;
  const int32_t width = viewport->w;
  const int32_t height = viewport->h;
  const int32_t right = static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(width));
  const float scale = focal / centre->z;
  const float cy = centre->y;
  const float projectedX = centre->x * scale;
  const float halfSize = scale * radius;
  const float widthF = IntToFloat(width);
  const float halfWidth = halfSize * aspect;
  const float rightF = IntToFloat(right);
  const float heightF = IntToFloat(height);
  const float screenX = widthF * 0.5f - projectedX;
  const float halfHeight = heightF * 0.5f;
  const float maxX = screenX + halfWidth;
  outMax->x = maxX;
  const float screenY = halfHeight + cy * scale;
  const float minX = screenX - halfWidth;
  const float minY = screenY - halfSize;
  *outMin = {minX, minY};
  outMax->y = screenY + halfSize;
  if (!(maxX < rightF)) {
    return 0;
  }
  if (!(minX > IntToFloat(left))) {
    return 0;
  }
  const int32_t top = viewport->y;
  const int32_t bottom = static_cast<int32_t>(static_cast<uint32_t>(top) + static_cast<uint32_t>(height));
  if (!(outMax->y < IntToFloat(bottom))) {
    return 0;
  }
  return minY > IntToFloat(top) ? 1u : 0u;
}
DETIP_NATIVE(sub_8228AF68, supportProjectSphereToScreenRect);

// fxNextGenEmitterSetParticle(emitter, program, aid): the emitter's particle program set, either the stream given or
// the fx particle asset of aid opened (the emitter then owns it). The assets the previous program had open are closed
// first (retail quirk: the previous program too, owned or not). A 7036 InsertEmitter record in the program names a
// child emitter asset, which is preloaded with what its 8017 and 8015 records name (its particle program and textures).
void fxNextGenEmitterSetParticle(fxNextGenEmitter_s* emitter, const fxNextGenOpCode_s* program, const uint8_t* aid) {
  if (emitter->program != nullptr) {
    assetManCloseData(emitter->program);
    emitter->program = nullptr;
    for (const void* child : {static_cast<const void*>(emitter->childEmitter), static_cast<const void*>(emitter->childProgram), static_cast<const void*>(emitter->childTexture), static_cast<const void*>(emitter->childTexture2)}) {
      if (child != nullptr) {
        assetManCloseData(child);
      }
    }
  }
  if (program != nullptr) {
    emitter->program = program;
    emitter->programOwned = 0;
  } else if (aid != nullptr && AidIsSet(aid)) {
    emitter->program = static_cast<const fxNextGenOpCode_s*>(asset::assetManOpen_821D1CD0(aid));
    emitter->programOwned = 1;
  }
  const fxNextGenOpCode_s* stream = emitter->program;
  if (stream == nullptr) {
    return;
  }
  // The 7036 record, found as fxNextGenEmitterFindOpcode does (inlined).
  const fxNextGenOpCode_s* record = stream;
  while (record->common.opCodeEnum != opCode_Particle_OnHit_InsertEmitter) {
    if (record->common.opCodeEnum == opCode_General_End) {
      return;
    }
    record = fxNextGenOpCodeNext(record);
  }
  const uint8_t* childAid = record->particleOnHitInsertEmitter.asset;
  if (!AidIsSet(childAid)) {
    return;
  }
  const fxNextGenOpCode_s* childAsset = static_cast<const fxNextGenOpCode_s*>(asset::assetManOpen_821D1CD0(childAid));
  emitter->childEmitter = childAsset;
  if (childAsset == nullptr) {
    return;
  }
  // Retail quirk: without an 8017 record the asset manager is asked to open aid 0 (null here).
  const fxNextGenOpCode_s* create = fxNextGenEmitterFindOpcode(childAsset, opCode_Emitter_Create);
  emitter->childProgram = static_cast<const fxNextGenOpCode_s*>(asset::assetManOpen_821D1CD0(create != nullptr ? create->emitterCreate.particleAid : nullptr));
  const fxNextGenOpCode_s* textures = fxNextGenEmitterFindOpcode(emitter->childEmitter, opCode_Emitter_SetDraw25D);
  if (textures == nullptr) {
    return;
  }
  const opCode_Emitter_SetDraw25D_Structure_s& draw = textures->emitterSetDraw25D;
  if (AidIsSet(draw.aid)) {
    emitter->childTexture = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(draw.aid));
  }
  if (AidIsSet(draw.normalAid)) {
    emitter->childTexture2 = static_cast<db::dbTexture_s*>(asset::assetManOpen_821D1CD0(draw.normalAid));
  }
}
DETIP_NATIVE(sub_8221A030, fxNextGenEmitterSetParticle);

// fxNextGenEmitterCreateInSlot(workspace, program, aid, capacity, pos, rot): a new emitter with room for capacity
// particles, cleared and set up: every particle on the free list, the last ending it, no spawning yet, its position and
// rotation, a dirty matrix, render type 6 until a texture sets one, its particle program and its sound unit. Returns
// the emitter, or null when the allocation fails.
fxNextGenEmitter_s* fxNextGenEmitterCreateInSlot(fxNextGenSceneWorkspace_s* workspace, const fxNextGenOpCode_s* program, const uint8_t* aid, uint32_t capacity, const ml::mlVec* pos, const ml::mlRot_s* rot) {
  const uint32_t size = (capacity & 0xFFFF) * static_cast<uint32_t>(sizeof(fxNextGenParticle_s)) + static_cast<uint32_t>(sizeof(fxNextGenEmitter_s) + sizeof(fxNextGenParticle_s));
  fxNextGenEmitter_s* emitter = static_cast<fxNextGenEmitter_s*>(gl::glMemAlloc(size));
  if (emitter == nullptr) {
    return nullptr;
  }
  std::memset(static_cast<void*>(emitter), 0, size);
  emitter->workspace = workspace;
  emitter->maxParticles = static_cast<int16_t>(capacity);
  emitter->shape = kShapePoint;
  emitter->childSlot = -1;
  emitter->spawnPeriod = kPeriodSpecial;
  emitter->life = kPeriodStopped;
  emitter->sizeScale = 1.0f;
  emitter->scaleBase = 1.0f;
  emitter->aspect = 1.0f;
  if (static_cast<int16_t>(capacity) - 1 > 0) {
    int32_t index = 0;
    do {
      fxNextGenParticle_s* particle = EmitterParticle(emitter, index);
      index = static_cast<int16_t>(index + 1);
      particle->state = static_cast<uint16_t>(index);
    } while (index < emitter->maxParticles - 1);
  }
  const int32_t count = emitter->maxParticles;
  EmitterParticle(emitter, count - 1)->state = kParticleNoNext;
  emitter->basePos = *pos;
  emitter->rot = *rot;
  emitter->matrixDirty = 1;
  emitter->velocityMode = kVelocityNone;
  emitter->renderType = kRenderTypeDefault;
  fxNextGenEmitterSetParticle(emitter, program, aid);
  scene::sceneSfxUnitInit(&emitter->sfxUnit);
  return emitter;
}
DETIP_NATIVE(sub_8221A218, fxNextGenEmitterCreateInSlot);

// fxNextGenEmitterFree(emitter): the emitter released: its sound unit, its model, the assets it opened (not the
// textures it shares), its hold on its parent (and the parent's link to it), its distortion effect told to go, and its
// memory.
void fxNextGenEmitterFree(fxNextGenEmitter_s* emitter) {
  scene::sceneSfxUnitRelease(app::appSceneGetSfx(EmitterScene(emitter)), &emitter->sfxUnit);
  if (emitter->model != nullptr) {
    gl::glModelKill(emitter->model);
  }
  if (emitter->program != nullptr && emitter->programOwned != 0) {
    assetManCloseData(emitter->program);
    emitter->program = nullptr;
  }
  if (emitter->textureShared == 0 && emitter->texture != nullptr) {
    assetManCloseData(emitter->texture);
  }
  if (emitter->texture2Shared == 0 && emitter->texture2 != nullptr) {
    assetManCloseData(emitter->texture2);
  }
  for (const void* child : {static_cast<const void*>(emitter->childEmitter), static_cast<const void*>(emitter->childProgram), static_cast<const void*>(emitter->childTexture), static_cast<const void*>(emitter->childTexture2)}) {
    if (child != nullptr) {
      assetManCloseData(child);
    }
  }
  fxNextGenEmitter_s* parent = emitter->parent;
  if (parent != nullptr) {
    const int32_t child = parent->childSlot;
    --parent->held;
    if (child != -1 && EmitterInSlot(parent->workspace, child) == emitter) {
      parent->childSlot = -1;
    }
  }
  effectPerturbationEmitter* distortion = emitter->distortion;
  if (distortion != nullptr) {
    distortion->ended = 1;
    emitter->distortion = nullptr;
  }
  gl::glMemFree(emitter);
}
DETIP_NATIVE(sub_8221A3A8, fxNextGenEmitterFree);

// g_fxTriangleTypeActive (0x82C37054): set while triangle particles are being drawn.
uint32_t* fxNextGenTriangleTypeActive() {
  static uint32_t active = 0;
  return &active;
}

// fxNextGenEmitterBeginState(emitter): the main camera brought up to date for the emitter's draw (and for triangles
// the flag that they draw), then the emitter's Z mode set when it has one. The rest of what the original set on the
// device here (the sprite batch's blend, mask, alpha mode and vertex size from the emitter's flags through draw25dBegin,
// the lit sprites' state through drawCommonBeginLitSprites) is the draws' own natively: fxNextGenDrawSprites and
// fxNextGenDrawLitSprites build each draw's state from the same fields.
void fxNextGenEmitterBeginState(fxNextGenEmitter_s* emitter) {
  constexpr uint32_t kLastZMode = 3;
  cam::camMainUpdate(render::renderGetDevice());
  if (emitter->renderType == kRenderTriangle) {
    *fxNextGenTriangleTypeActive() = 1;
    cam::camMainUpdate(render::renderGetDevice());
  }
  const uint32_t zMode = emitter->zMode;
  if (zMode <= kLastZMode) {
    render::drawCommonSetZMode(render::renderGetDevice(), zMode);
  }
}
DETIP_NATIVE(sub_8221A528, fxNextGenEmitterBeginState);

}  // namespace detip::native::fx
