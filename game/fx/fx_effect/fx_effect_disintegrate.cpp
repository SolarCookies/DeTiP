// fx_effect_disintegrate, native: an avatar breaking up into particles: a grid of 48 by 48 particles spread over its
// camera facing silhouette, thrown up toward a target and drawn back together there (its constructor, tick,
// particles, destructor and messages), the avatar drawn into the effect's texture once, and each particle drawn as a
// piece of that picture (docs/native_device_draw.md, "The disintegrate effect").

#include <algorithm>
#include <bit>
#include <cmath>
#include <memory>

#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar.h"
#include "game/cam/cam.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/render/render_device_draw.h"
#include "game/render/render_resources.h"
#include "game/rendermanager/rendermanager.h"
#include "game/scene/scene_obj/scene_obj_draw/scene_obj_draw_params.h"
#include "game/scenegraph/scenegraph.h"
#include "ml/ml_constants.h"
#include "ml/ml_d3dx.h"
#include "ml/ml_fpu.h"
#include "ml/ml_half.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_vec_ops.h"
#include "render/render_frame.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

constexpr uint32_t kEffectList = 4;

// The texture the avatar is drawn into: 128 by 128, one level, of this format, in the default pool.
constexpr uint32_t kTextureSize = 128;
constexpr uint32_t kTextureFormat = 0x18280186;
constexpr uint32_t kTextureType = 3;
constexpr uint8_t kOpaque = 255;

constexpr float kApexHeight = 80.0f;                                 // 0x821616C8, above the higher of start and target
constexpr float kDoubleGravity = 100.0f;                             // 0x8215C72C
constexpr float kGravity = 50.0f;                                    // 0x820E74EC
constexpr float kLandTime = 2.0f;                                    // 0x820E6F80, seconds before it can land
constexpr float kFlyTime = std::bit_cast<float>(0x3E99999Au);        // 0.3, 0x8210AA10, seconds before it flies
constexpr float kTurnRate = 3.0f;                                    // 0x8212B3DC, radians a second; also the radius in avatar radii
constexpr float kGatherStart = 0.5f;                                 // 0x820CC70C, seconds before the particles gather
constexpr float kGatherRate = std::bit_cast<float>(0x3F2AAAABu);     // 0.6666667, 0x82161714
constexpr float kGatherMost = std::bit_cast<float>(0x3E4CCCCDu);     // 0.2, 0x820C92DC, of the gap a frame
constexpr float kGatherLeast = std::bit_cast<float>(0x3CA3D70Au);    // 0.02, 0x82161120
constexpr float kGridStep = std::bit_cast<float>(0x3CAAAAABu);       // 1 / 48, 0x82161828
constexpr float kLengthRange = 6.0f;                                 // 0x821319B0
constexpr float kLengthLeast = 4.0f;                                 // 0x8216118C
constexpr float kSmallestRadius = 8.0f;                              // 0x82152408
constexpr float kParallel = std::bit_cast<float>(0x38D1B717u);       // 0.0001, 0x82161404

// The snapshot's clear: D3DCOLOR 0x00808080 (grey, alpha 0), so what the avatar does not cover fails the pieces' alpha
// test.
constexpr float kClearGrey = 128.0f / 255.0f;

// The pieces' draw: a quad list of four vertices a particle (g_declAvatarShatter, 8 bytes each), the box their positions
// are packed in at vertex shader constant c4, the alpha test GREATER 180 / 255 with blending off and the depth tested
// and written. Each 10 bit field of a position is its place across the box times 1023, x positive and y and z
// negated, as the original computes them before packing.
constexpr uint32_t kBoxConstant = 4;
constexpr uint32_t kVerticesPerPiece = 4;
constexpr uint32_t kCompareGreater = 4;
constexpr float kPieceAlphaRef = std::bit_cast<float>(0x3F34B4B5u);  // 0.70588237, 180 / 255
constexpr float kFieldScale = 1023.0f;                               // 0x82161B24 (and -1023, 0x82161B28)
constexpr uint64_t kSamplerMask = 0x80000000u;

void PreDrawSetupSlot(effectBase* effect, [[maybe_unused]] gpu::D3DDevice* device) {
  effectDisintegrate__preDrawSetup(EffectAs<effectDisintegrate>(effect));
}

// A point of the box, packed: x, then y and z negated before they are shifted in (the original's integer sums, which
// wrap as they do on the console for a point outside the box).
uint32_t PackPosition(float x, float y, float z) {
  const int32_t fieldX = fpu::ConvertToInt32TowardZero(static_cast<double>(x * kFieldScale));
  const int32_t fieldY = fpu::ConvertToInt32TowardZero(static_cast<double>(y * -kFieldScale));
  const int32_t fieldZ = fpu::ConvertToInt32TowardZero(static_cast<double>(z * -kFieldScale));
  const uint32_t yz = (static_cast<uint32_t>(fieldZ) << 10) + static_cast<uint32_t>(fieldY);
  return static_cast<uint32_t>(fieldX) - (yz << 10);
}

// A point in view space, the main camera's view matrix's rows applied (row vectors, the translation in the fourth row).
ml::mlVec ViewPoint(const ml::mlMtx44& view, const ml::mlVec& point) {
  return TransformPoint(point, view);
}

}  // namespace

// effectDisintegrate's vtable (0x821199E8).
const effectFuncs_s* effectDisintegrateGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectDisintegrate__vector_deleting_dtor>, TickSlot<effectDisintegrate__tick>, PreDrawSetupSlot, DrawSlot<effectDisintegrate__draw>, SendMsgSlot<effectDisintegrate__sendMsg>});
  return table;
}

// effectDisintegrate::`vector deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of
// flags asks. Returns this.
effectDisintegrate* effectDisintegrate__vector_deleting_dtor(effectDisintegrate* self, uint32_t flags) {
  return DeletingDestructor(effectDisintegrate__dtor, self, flags);
}
DETIP_NATIVE(sub_82214988, effectDisintegrate__vector_deleting_dtor);

// effectDisintegrate::~effectDisintegrate(this): its texture released, then the base.
void effectDisintegrate__dtor(effectDisintegrate* self) {
  gpu::D3DTexture* texture = self->texture;
  self->base.vtable = effectDisintegrateGetFuncs();
  ReleaseResource(texture);
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_822149D8, effectDisintegrate__dtor);

// effectDisintegrate::sendMsg(this, msg): the avatar the callback is for forgotten when that avatar goes.
void effectDisintegrate__sendMsg(effectDisintegrate* self, const obj::objMsg_s* msg) {
  if (msg->id != kMsgAvatarRemoved) {
    return;
  }
  if (reinterpret_cast<const effectMsgAvatar_s*>(msg)->avatar != self->callbackAvatar) {
    return;
  }
  self->callbackAvatar = nullptr;
}
DETIP_NATIVE(sub_82215C88, effectDisintegrate__sendMsg);

// effectDisintegrate::effectDisintegrate(this, scene, avatar, target, callback, callbackAvatar, callbackData): the
// avatar drawn into a new 128 by 128 texture and broken into particles over its silhouette, the effect at the avatar
// and thrown so its arc peaks 80 above the higher of the avatar and the target and comes down on the target under a
// gravity of 50. The avatar is made opaque first. Returns this.
effectDisintegrate* effectDisintegrate__effectDisintegrate(effectDisintegrate* self, app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* target, effectDisintegrateCallback callback, avatar::avatarInst_s* callbackAvatar, void* callbackData) {
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->base.vtable = effectDisintegrateGetFuncs();
  self->target = *target;
  self->texture = gpu::D3DDevice_CreateTexture(kTextureSize, kTextureSize, 1, 1, 0, kTextureFormat, 0, kTextureType);
  self->callback = callback;
  self->callbackAvatar = callbackAvatar;
  self->callbackData = callbackData;
  *avatar::avatarInstGetDrawAlpha(avatar) = kOpaque;
  effectDisintegrate__renderToTexture(self, avatar);
  effectDisintegrate__initParticles(self, avatar);
  avatar::avatarPosGet(avatar, &self->base.pos);
  const float startY = self->base.pos.y;
  const float targetY = self->target.y;
  self->time = 0.0f;
  self->base.flags |= kEffectAnyDistance;
  const float apex = std::max(startY, targetY) + kApexHeight;
  const float dx = self->target.x - self->base.pos.x;
  const float dz = self->target.z - self->base.pos.z;
  const float rise = apex - startY;
  const float dzScaled = dz * kGravity;
  const float dxScaled = dx * kGravity;
  const float upSpeed = std::sqrt(rise * kDoubleGravity);
  const float upSquared = upSpeed * upSpeed;
  const float fall = startY - targetY;
  const float downSpeedX = std::sqrt(upSquared + fall * kDoubleGravity);
  const float downSpeedZ = std::sqrt(upSquared + fall * kDoubleGravity);
  self->velocity = {dxScaled / (downSpeedX + upSpeed), upSpeed, dzScaled / (downSpeedZ + upSpeed)};
  return self;
}
DETIP_NATIVE(sub_822147C8, effectDisintegrate__effectDisintegrate);

// effectDisintegrate::tick(this, dt): the time moved on with the scene's clock. Once 2 seconds are gone and the effect
// has come down below its target it is over: the callback runs (when there is a callback avatar) and it returns 1.
// After 0.3 seconds the effect flies under gravity. Each particle turns about the centre at 3 radians a second and,
// from 0.5 seconds on, closes a share of its gap to its place around the centre that grows from 0.02 to 0.2 over 1.5
// seconds. Returns 0 while it runs.
int32_t effectDisintegrate__tick(effectDisintegrate* self, float dt) {
  scene::sceneTime_s* clock = app::appSceneGetTime(self->base.scene);
  float step;
  if (!(scene::sceneTimeGetPause(clock) <= 0.0f)) {
    step = 0.0f;
  } else {
    step = scene::sceneTimeGetScale(clock) * app::appGetDeltaTick();
  }
  self->time += step;
  const float now = self->time;
  if (!(now <= kLandTime) && self->base.pos.y < self->target.y) {
    avatar::avatarInst_s* callbackAvatar = self->callbackAvatar;
    if (callbackAvatar != nullptr) {
      self->callback(callbackAvatar, self->callbackData.get());
    }
    return 1;
  }
  if (!(now <= kFlyTime)) {
    self->velocity.y -= dt * kGravity;
    self->base.pos += self->velocity * dt;
  }
  const float turn = dt * kTurnRate;
  const ml::mlVec& centre = self->base.pos;
  for (effectDisintegrateParticle_s& particle : self->particles) {
    particle.yaw += turn;
    ml::mlVec offset{0.0f, 0.0f, 0.0f};
    ml::mlVecFromPitchYawRad(&offset, particle.pitch, particle.yaw, particle.length);
    const float since = self->time - kGatherStart;
    const ml::mlVec place = centre + offset;
    const float clamped = std::min(std::max(0.0f, since * kGatherRate), 1.0f);
    // Frame rate fix: the original closes the whole share every frame, whatever its length, so above 30 fps the cloud
    // drew together too fast.
    const float share = frame_rate::ShareOver(clamped * kGatherMost + kGatherLeast, frame_rate::FrameSeconds());
    particle.pos = Lerp(particle.pos, place, share);
  }
  return 0;
}
DETIP_NATIVE(sub_82214A60, effectDisintegrate__tick);

// effectDisintegrate::initParticles(this, avatar): the particles laid out in a 48 by 48 grid over the avatar's camera
// facing extents (from its top left corner, two extents across and down), each at a random distance of 4 to 10 from
// the centre, a random yaw and a random pitch within a half turn of level. The particle size is the avatar's radius
// over 48, the effect's radius three avatar radii.
void effectDisintegrate__initParticles(effectDisintegrate* self, avatar::avatarInst_s* avatar) {
  ml::mlVec centre;
  ml::mlVec right;
  ml::mlVec up;
  meGetBoundingExtents(avatar, &centre, &right, &up, &self->particleSize);
  const float radius = self->particleSize;
  const ml::mlVec corner = centre + up - right;
  self->base.radius = radius * kTurnRate;
  self->particleSize = radius * kGridStep;
  effectDisintegrateParticle_s* particle = self->particles;
  for (int32_t row = 0; row < static_cast<int32_t>(kDisintegrateGridSide); ++row) {
    const float down = static_cast<float>(row) * 2.0f * kGridStep;
    for (int32_t column = 0; column < static_cast<int32_t>(kDisintegrateGridSide); ++column) {
      const float across = static_cast<float>(column) * 2.0f * kGridStep;
      particle->pos = corner + right * across - up * down;
      particle->pitch = RandomUnit() * ml::kPi - ml::kHalfPi;
      particle->yaw = RandomUnit() * ml::kTwoPi;
      particle->length = RandomUnit() * kLengthRange + kLengthLeast;
      ++particle;
    }
  }
}
DETIP_NATIVE(sub_82215750, effectDisintegrate__initParticles);

// effectDisintegrate::renderToTexture(this, avatar): the avatar drawn into the effect's 128 by 128 texture, cleared to
// grey with no alpha first, through a projection that fits its camera facing extents: the main camera's view, and an
// off centre perspective whose sides are the extents' top left and bottom right corners carried to the near plane. The
// original drew into its downsample surface and resolved it into the texture; natively the draw is an offscreen pass
// of the open frame into the texture's render texture (render_command_buffer.h), with the lights and the camera as they
// are now (a captured state stands for the original's draw without a view, as the water's cube does).
void effectDisintegrate__renderToTexture(effectDisintegrate* self, avatar::avatarInst_s* avatar) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  const render::TextureId target = render::renderTextureGetDrawTarget(self->texture);
  if (device == nullptr || !target) {
    return;
  }
  ml::mlVec centre;
  ml::mlVec right;
  ml::mlVec up;
  meGetBoundingExtents(avatar, &centre, &right, &up, nullptr);
  const ml::mlVec bottomRight = centre - up + right;
  const ml::mlVec topLeft = centre + up - right;
  const cam::camMainWorkspace_s* const camera = cam::camMainGetWorkspace();
  const ml::mlVec a = ViewPoint(camera->viewMtx, bottomRight);
  const ml::mlVec b = ViewPoint(camera->viewMtx, topLeft);
  const float nearZ = camera->virtCam->nearDist;
  const float farZ = camera->virtCam->farDist;
  const float toNearB = -(nearZ / b.z);
  const float toNearA = -(nearZ / a.z);
  ml::mlMtx44 projection;
  d3dx::D3DXMatrixPerspectiveOffCenterRH(&projection, b.x * toNearB, a.x * toNearA, a.y * toNearA, b.y * toNearB, nearZ, farZ);
  auto state = std::make_unique<rendermanager::rendermanagerGlobalState_s>();
  rendermanager::rendermanagerCaptureGlobalState(state.get(), 0, 0, self->base.scene, 0);
  state->screenMaskValid = 0;
  render::View view;
  view.view = camera->viewMtx;
  view.projection = projection;
  view.position = *cam::camMainGetPosPtr();
  view.viewport = {0.0f, 0.0f, static_cast<float>(kTextureSize), static_cast<float>(kTextureSize)};
  view.depth_range[0] = 1.0f;
  view.depth_range[1] = 0.0f;
  scenegraph::scenegraphDrawPushProjMtx();
  scenegraph::scenegraphDrawSetProjectionMtx(&projection);
  render::renderDeviceBeginOffscreen(device, view);
  scene::sceneObjDrawParams_s params{};
  params.pass = scene::kDrawPassOpaque;
  params.device = device;
  params.state = reinterpret_cast<const scene::sceneObjDrawView_s*>(state.get());
  avatar::meDrawInst(avatar, &params);
  render::renderDeviceEndOffscreen(device, render::Offscreen{target, 0, true, {kClearGrey, kClearGrey, kClearGrey, 0.0f}});
  scenegraph::scenegraphDrawPopProjMtx();
}
DETIP_NATIVE(sub_82215368, effectDisintegrate__renderToTexture);

// effectDisintegrate::preDrawSetup(this): the device set for the pieces: their declaration, the shatter vertex shader
// and the copy pixel shader, no stencil, blending off, the alpha test GREATER 180 / 255, and the depth on, tested (with
// a depth buffer) and written.
void effectDisintegrate__preDrawSetup([[maybe_unused]] effectDisintegrate* self) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  render::renderDeviceSetVertexDeclaration(device, render::renderGetVertexDeclaration(render::renderDeclarationId::kAvatarShatter));
  render::renderDeviceSetVertexShader(device, render::renderGetVertexShader(render::renderShaderId::kAvatarShatterVertexShader));
  render::renderDeviceSetPixelShader(device, render::renderGetPixelShader(render::renderShaderId::kCopyPixelShader));
  render::renderDeviceSetStencilMode(device, 0);
  render::renderDeviceSetAlphaBlendEnable(device, 0);
  render::renderDeviceSetAlphaTestEnable(device, 1);
  render::renderDeviceSetAlphaFunc(device, kCompareGreater);
  render::renderDeviceSetAlphaRef(device, kPieceAlphaRef);
  render::renderDeviceSetDepthEnable(device, 1);
  render::renderDeviceSetDepthTest(device, render::renderDeviceHasDepthBuffer(device));
  render::renderDeviceSetDepthWrite(device, 1);
}
DETIP_NATIVE(sub_82214D48, effectDisintegrate__preDrawSetup);

// effectDisintegrate::draw(this): each particle a camera facing quad of twice its size, a piece of the snapshot: the last
// frame's camera into c0 to c3, the snapshot on sampler 0, and the box the positions are packed in into c4: its corner
// the first particle less the effect's radius, its side twice the radius. A piece's uv starts at its row and column over
// 48 and spans one step down and two across (the original's sums, kept), as halves.
void effectDisintegrate__draw(effectDisintegrate* self) {
  gpu::D3DDevice* const device = render::renderGetDevice();
  render::drawCommonSetVertexShaderTransformMtxLastFrameMtxs(nullptr, nullptr);
  render::renderDeviceSetTexture(device, 0, self->texture != nullptr ? self->texture->gpu : render::TextureId{}, 0, kSamplerMask);
  ml::mlVec right;
  ml::mlVec up;
  meGetUnitCameraVectors(&right, &up);
  const float radius = self->base.radius;
  const ml::mlVec& first = self->particles[0].pos;
  const float side = radius * 2.0f;
  const float box[4] = {first.x - radius, first.y - radius, first.z - radius, side};
  render::renderDeviceSetVertexShaderConstantF(device, kBoxConstant, box, 1);
  const float inverse = 1.0f / side;
  const float size = self->particleSize;
  const ml::mlVec r = right * size;
  const ml::mlVec u = up * size;
  auto* out = static_cast<render::renderAvatarShatterVertex_s*>(render::renderDeviceBeginVertices(device, render::kPrimitiveQuadList, kDisintegrateParticleCount * kVerticesPerPiece, sizeof(render::renderAvatarShatterVertex_s)));
  if (out == nullptr) {
    return;
  }
  const auto pack = [&](float x, float y, float z) { return PackPosition((x - box[0]) * inverse, (y - box[1]) * inverse, (z - box[2]) * inverse); };
  const auto vertex = [&](uint32_t position, float s, float t) { return render::renderAvatarShatterVertex_s{position, {ml::mlFloatToHalf(s), ml::mlFloatToHalf(t)}}; };
  const effectDisintegrateParticle_s* particle = self->particles;
  float rowV = 0.0f;
  for (uint32_t row = 0; row < kDisintegrateGridSide; ++row) {
    const float nextV = rowV + kGridStep;
    float columnU = 0.0f;
    for (uint32_t column = 0; column < kDisintegrateGridSide; ++column) {
      const ml::mlVec& p = particle->pos;
      const float stepU = columnU + kGridStep;
      const float farU = stepU + kGridStep;
      out[0] = vertex(pack(((p.x - r.x) + u.x), ((p.y - r.y) + u.y), ((p.z - r.z) + u.z)), columnU, rowV);
      out[1] = vertex(pack(((p.x - r.x) - u.x), ((p.y - r.y) - u.y), ((p.z - r.z) - u.z)), columnU, nextV);
      out[2] = vertex(pack(((p.x + r.x) - u.x), ((p.y + r.y) - u.y), ((p.z + r.z) - u.z)), farU, nextV);
      out[3] = vertex(pack(((p.x + u.x) + r.x), ((p.y + u.y) + r.y), ((p.z + u.z) + r.z)), farU, rowV);
      out += kVerticesPerPiece;
      columnU = stepU;
      ++particle;
    }
    rowV = nextV;
  }
  render::renderDeviceEndVertices(device);
}
DETIP_NATIVE(sub_82214EA0, effectDisintegrate__draw);

// meGetBoundingExtents(avatar, centre, right, up, radius): the avatar's bounding sphere centre, and the camera's unit
// right and up vectors scaled by its radius (at least 8), which is stored at radius when given.
void meGetBoundingExtents(avatar::avatarInst_s* avatar, ml::mlVec* centre, ml::mlVec* right, ml::mlVec* up, float* radius) {
  meGetUnitCameraVectors(right, up);
  float found;
  avatar::avatarExtentGetBoundingSphereTransformed(avatar, centre, &found);
  const ml::mlVec upNow = *up;
  const float scale = std::max(kSmallestRadius, found);
  *up = upNow * scale;
  const ml::mlVec rightNow = *right;
  *right = rightNow * scale;
  if (radius != nullptr) {
    *radius = scale;
  }
}
DETIP_NATIVE(sub_82215A88, meGetBoundingExtents);

// meGetUnitCameraVectors(right, up): the main camera's unit right vector (its direction crossed with the world's up, or
// with the world's x when the camera looks almost straight up or down), and up as right crossed with the direction.
void meGetUnitCameraVectors(ml::mlVec* right, ml::mlVec* up) {
  const ml::mlVec& direction = cam::camMainGetWorkspace()->dirVec;
  *right = {-direction.z, 0.0f, direction.x};
  const float length = Length(*right);
  if (!(length <= kParallel)) {
    *right *= 1.0f / length;
  } else {
    *right = {direction.y, -direction.x, 0.0f};
    *right *= ml::mlFastInvSqrt(LengthSq(*right));
  }
  *up = Cross(*right, direction);
}
DETIP_NATIVE(sub_82215B38, meGetUnitCameraVectors);

}  // namespace detip::native::fx
