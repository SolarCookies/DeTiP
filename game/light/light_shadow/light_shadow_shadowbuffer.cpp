// light_shadow_shadowbuffer, native: the shadow buffers of the frames: the view and projection matrices of each buffer
// and the test of whether a caster's shadow can be seen.
//
// Not native: lightShadowShadowBufferUnlockPhysicalBlock (it reprotects physical memory and unlocks Direct3D resources,
// guest hardware) and lightShadowShadowBufferAddShadow (it reads and writes five avatarInst_s fields, which wait for the
// avatar's native layout).

#include <algorithm>
#include <atomic>
#include <cmath>

#include "game/cam/cam.h"

#include "game/avatar/avatar_pos_ida.h"
#include "game/avatar/avatar_types.h"
#include "game/light/light.h"
#include "game/light/light_pending.h"
#include "game/ml/ml_mtx.h"
#include "ml/ml_isect.h"
#include "ml/ml_vec_ops.h"
#include "core/native.h"
#include "core/native_alloc.h"

namespace detip::native::light {

namespace {

// The most casters a list holds, and the most of them that are of low priority.
constexpr int32_t kMaxCasters = 256;
constexpr int32_t kMaxLowPriorityCasters = 86;

// The plane that last rejected a caster's shadow (the guest's byte at 0x83E9CD12, its owner not known yet).
uint8_t g_shadowCullPlane = 0;

// How a caster goes in the list, each 0 or 1.
struct CasterFlags {
  uint32_t useAvatarDrawFunc;
  uint32_t isHighPriority;
  uint32_t alwaysRenderFirst;
  uint32_t useSweptVisibilityTest;
  uint32_t visible;  // the avatar itself is in view, not only its shadow
};

// A caster's flag, when its bit is set.
constexpr uint32_t Flag(uint32_t value, uint32_t flag) {
  return (value & 1u) != 0 ? flag : 0u;
}

// The avatar put at the end of a list with room for it, as it stands now: its flags, position, basis and squared
// distances from the camera and the light. Its index.
int32_t AddCaster(lightShadowShadowBuffer_s& buffer, avatar::avatarInst_s* avatar, const ml::mlVec& position, float radius, const CasterFlags& flags) {
  const int32_t index = buffer.shadowCount;
  lightShadowData_s& data = buffer.shadows[index];
  data.avatar = avatar;
  data.flags = kShadowFlagValid | Flag(flags.useSweptVisibilityTest, kShadowFlagSweptVisibilityTest) | Flag(flags.isHighPriority, kShadowFlagHighPriority) | Flag(flags.alwaysRenderFirst, kShadowFlagAlwaysRenderFirst) | Flag(flags.visible, kShadowFlagParentModelVisible) | Flag(flags.useAvatarDrawFunc, kShadowFlagAvatarDrawFunc);
  data.threadState = avatar->_threadStateContainer.state.get();
  data.radius = radius;
  data.shadowModel = avatar->_model.draw.get();
  data.position = position;

  ml::mlVec camera;
  cam::camMainGetPos(&camera);
  data.distSqrFromCam = DistanceSq(camera, position);

  const ml::mlVec* const light = lightShadowGetGlobalLightSourceOverridePtr();
  data.distSqrFromLight = DistanceSq(*light, position);
  data.basis = avatar->_mtx.basis;

  buffer.shadowCount = index + 1;
  if (flags.isHighPriority == 0) {
    ++buffer.lowPriorityShadowCount;
  }
  return index;
}

// Whether the shadow of a sphere, swept away from the light down to a radius below the ground (as meIsShadowVisible
// follows it), can reach the frustum: it can unless the whole sweep is behind one plane.
bool SweptShadowReaches(const ml::mlFrustum_s& frustum, const ml::mlVec& centre, const ml::mlVec& light, float radius) {
  const float dy = centre.y - light.y;
  if (!(dy < 0.0f)) {
    return false;
  }
  const float scale = -((centre.y + radius) / dy);
  const ml::mlVec end = {centre.x + (centre.x - light.x) * scale, centre.y + dy * scale, centre.z + (centre.z - light.z) * scale};
  return std::ranges::none_of(frustum.planes, [&](const ml::mlVec4& plane) {
    const auto outside = [&](const ml::mlVec& point) { return plane.x * point.x + plane.y * point.y + plane.z * point.z - plane.w > radius; };
    return outside(centre) && outside(end);
  });
}

}  // namespace

// lightShadowGetShadowBuffers(): the frames' shadow buffers, made cleared on first use.
lightShadowShadowBuffers_s* lightShadowGetShadowBuffers() {
  static lightShadowShadowBuffers_s* const buffers = New<lightShadowShadowBuffers_s>();
  return buffers;
}

// lightShadowShadowBufferBuildTransformMatrices(eye, at, buffer, size, pullBack, depth): the buffer's orthographic
// projection of the size, from a near plane pullBack before the target (at 0 at the least) to depth past it, and its
// view from the eye at the target with x as up. The original's unused r5 to r7 are left out.
void lightShadowShadowBufferBuildTransformMatrices(const ml::mlVec* eye, const ml::mlVec* at, uint32_t buffer, float size, float pullBack, float depth) {
  const ml::mlVec up = {1.0f, 0.0f, 0.0f};
  const float distance = Distance(*at, *eye);
  const float nearPlane = std::max(0.0f, distance - pullBack);
  const float farPlane = distance + depth;
  lightShadowShadowBuffer_s& target = lightShadowGetShadowBuffers()->buffers[buffer];
  d3dx::D3DXMatrixOrthoLH(&target.projection, size, size, nearPlane, farPlane);
  d3dx::D3DXMatrixLookAtLH(&target.view, eye, at, &up);
}
DETIP_NATIVE(sub_8222C6C8, lightShadowShadowBufferBuildTransformMatrices);

// lightShadowShadowBufferSetTransformMatrices(buffer, view, projection): the buffer's two matrices set.
void lightShadowShadowBufferSetTransformMatrices(uint32_t buffer, const ml::mlMtx44* view, const ml::mlMtx44* projection) {
  lightShadowShadowBuffer_s& target = lightShadowGetShadowBuffers()->buffers[buffer];
  if (view != &target.view) {
    target.view = *view;
  }
  if (projection != &target.projection) {
    target.projection = *projection;
  }
}
DETIP_NATIVE(sub_8222C780, lightShadowShadowBufferSetTransformMatrices);

// meIsShadowVisible(centre, light, radius, inView): whether a caster's shadow can be seen. The caster in the camera's
// frustum is (inView set to 1); else its shadow is followed from the centre away from the light down to the plane a
// radius below the ground, and any of the four points a quarter of the way apart in the frustum is (inView set to 0).
// A light level with the centre never is.
int32_t meIsShadowVisible(const ml::mlVec* centre, const ml::mlVec* light, float radius, uint32_t* inView) {
  const ml::mlFrustum_s* frustum = &cam::camMainGetWorkspace()->clipFrustum;
  if (ml::mlSphereInFrustum(frustum, centre, radius, &g_shadowCullPlane)) {
    if (inView != nullptr) {
      *inView = 1;
    }
    return 1;
  }
  if (inView != nullptr) {
    *inView = 0;
  }
  const ml::mlVec away = *centre - *light;
  if (away.y == 0.0f) {
    return 0;
  }
  const ml::mlVec step = away * (-((centre->y + radius) / away.y) * 0.25f);
  ml::mlVec point = *centre;
  for (int32_t i = 0; i < 4; ++i) {
    point += step;
    if (ml::mlSphereInFrustum(frustum, &point, radius, &g_shadowCullPlane)) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_8222CC88, meIsShadowVisible);

// lightShadowShadowBufferGetUVTransformMatrix(out, buffer): the buffer's view times projection, then scaled by a half
// (y flipped) and moved by a half, taking clip space to the buffer's texture coordinates.
void lightShadowShadowBufferGetUVTransformMatrix(ml::mlMtx44* out, uint32_t buffer) {
  ml::mlMtx44 scale;
  ml::mlMtx44 offset;
  ml::mlMtxIdentity(&scale);
  scale.m[0][0] = 0.5f;
  scale.m[1][1] = -0.5f;
  ml::mlMtxIdentity(&offset);
  offset.m[3][0] = 0.5f;
  offset.m[3][1] = 0.5f;
  const lightShadowShadowBuffer_s& source = lightShadowGetShadowBuffers()->buffers[buffer];
  d3dx::D3DXMatrixMultiply(out, &source.view, &source.projection);
  d3dx::D3DXMatrixMultiply(out, out, &scale);
  d3dx::D3DXMatrixMultiply(out, out, &offset);
}
DETIP_NATIVE(sub_8222C448, lightShadowShadowBufferGetUVTransformMatrix);

// lightShadowShadowBufferUnlockPhysicalBlock(): the shadow buffers' block given back to the GPU (read write and write
// combined again, both textures unlocked) and marked unlocked.
void lightShadowShadowBufferUnlockPhysicalBlock() {
  lightShadowShadowBuffers_s* buffers = lightShadowGetShadowBuffers();
  render::renderPhysicalBlockUnprotect(buffers->blockAddress, buffers->blockSize);
  render::renderResourceUnlock(buffers->blockResourceA);
  render::renderResourceUnlock(buffers->blockResourceB);
  buffers->blockLocked = 0;
  std::atomic_thread_fence(std::memory_order_seq_cst);
}
DETIP_NATIVE(sub_8222C118, lightShadowShadowBufferUnlockPhysicalBlock);

// lightShadowShadowBufferAddShadow(avatar, radius, height, useAvatarDrawFunc, isHighPriority, alwaysRenderFirst,
// useSweptVisibilityTest, skipVisibilityTest, frameIndex): the avatar added to the frame's shadow casters, with whether
// its shadow is visible (tested against the camera's frustum while its countdown runs, else against the light, the
// countdown then restarted at 5 to 9 frames), its flags, position, basis and squared distances from the camera and the
// light. The caster's index, or -1 when it has no size or the list (or its low priority part) is full.
int32_t lightShadowShadowBufferAddShadow(avatar::avatarInst_s* avatar, float radius, float height, uint32_t useAvatarDrawFunc, uint32_t isHighPriority, uint32_t alwaysRenderFirst, uint32_t useSweptVisibilityTest, uint32_t skipVisibilityTest, uint32_t frameIndex) {
  constexpr uint32_t kAvatarSkipShadowTest = 0x2;
  uint32_t visibleFlag = 1;
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  if (!(radius > 0.0f) || !(height > 0.0f)) {
    return -1;
  }
  lightShadowShadowBuffer_s& buffer = lightShadowGetShadowBuffers()->buffers[frameIndex];
  if (buffer.shadowCount >= kMaxCasters) {
    return -1;
  }
  if (isHighPriority == 0 && buffer.lowPriorityShadowCount >= kMaxLowPriorityCasters) {
    return -1;
  }
  // Retail quirk: with the test skipped the visible bit is 1, from the flag's store.
  uint32_t visible = 1;
  if (skipVisibilityTest == 0 && (avatar->_draw.flags & kAvatarSkipShadowTest) == 0) {
    const int32_t countdown = avatar->_model.shadowVisibilityCountdown;
    if (countdown > 0) {
      avatar->_model.shadowVisibilityCountdown = countdown - 1;
      visible = ml::mlSphereInFrustum(&cam::camMainGetWorkspace()->clipFrustum, &position, radius, lightShadowGetCasterCullPlane()) ? 1u : 0u;
    } else {
      const ml::mlVec* const light = lightShadowGetGlobalLightSourceOverridePtr();
      if (meIsShadowVisible(&position, light, radius, &visibleFlag) == 0) {
        return -1;
      }
      const int32_t random = libcmt::rand();
      avatar->_model.shadowVisibilityCountdown = random % 5 + 5;
      visible = visibleFlag;
    }
  }

  return AddCaster(buffer, avatar, position, radius, {useAvatarDrawFunc, isHighPriority, alwaysRenderFirst, useSweptVisibilityTest, visible});
}
DETIP_NATIVE(sub_8222C1B8, lightShadowShadowBufferAddShadow);

// lightShadowShadowBufferAddLeftOut(avatar, radius, isHighPriority, frameIndex): native only. An avatar
// lightShadowShadowBufferAddShadow turned away, added after all when its shadow can be seen and the list has room. The
// original turns away every low priority caster past the 86th, and an avatar out of view whose shadow is in view only
// between the four points it looks at (likely with the long shadows of a low sun), so shadows came and went as the
// camera turned. Called once the tick's list is made, so what the original adds is unchanged, and it leaves the
// avatar's countdown and the random numbers alone: those are the game's, and a recorded playthrough repeats them.
void lightShadowShadowBufferAddLeftOut(avatar::avatarInst_s* avatar, float radius, uint32_t isHighPriority, uint32_t frameIndex) {
  lightShadowShadowBuffer_s& buffer = lightShadowGetShadowBuffers()->buffers[frameIndex];
  if (buffer.shadowCount >= kMaxCasters) {
    return;
  }
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  const ml::mlFrustum_s& frustum = cam::camMainGetWorkspace()->clipFrustum;
  uint8_t plane = 0;
  const bool inView = ml::mlSphereInFrustum(&frustum, &position, radius, &plane);
  if (inView || SweptShadowReaches(frustum, position, *lightShadowGetGlobalLightSourceOverridePtr(), radius)) {
    AddCaster(buffer, avatar, position, radius, {1, isHighPriority, 0, 0, inView ? 1u : 0u});
  }
}

}  // namespace detip::native::light
