// weather_components_lightning, native: lightning (type 15). In a storm (cloud cover and rain both above 0.975) a bolt
// strikes every 10 to 20 seconds, 1500 to 3000 units out in front of the camera, with its thunder and a brief flash.

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cam/cam.h"
#include "game/draw/draw_device_pending.h"
#include "game/weather/weather_support.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rsqrt.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::weather {

namespace {

namespace fpu = ml::fpu;

constexpr uint32_t kVertexBufferBytes = 4480;
constexpr uint32_t kVertexBufferUsage = 8;
constexpr uint32_t kVertexBufferPool = 1;

constexpr float kStormLevel = std::bit_cast<float>(0x3F79999Au);    // 0.975, 0x821617F0
constexpr float kStrikeDelay = 10.0f;                                 // 0x8210A9F4: 10 to 20 seconds
constexpr float kShowTimeRange = std::bit_cast<float>(0x3E99999Au);  // 0.3, 0x8210AA10
constexpr float kShowTimeMin = std::bit_cast<float>(0x3E4CCCCDu);    // 0.2, 0x820C92DC
constexpr float kHeadingRange = std::bit_cast<float>(0x3FF1463Bu);   // 0.6 pi, 0x82161AD4
constexpr float kHeadingHalf = std::bit_cast<float>(0x3F71463Bu);    // 0.3 pi, 0x82161AD0
constexpr float kDistance = 1500.0f;                                   // 0x821614A4: 1500 to 3000
constexpr float kHeight = 1400.0f;                                     // 0x82161ACC
constexpr float kFlashRange = std::bit_cast<float>(0x3F666666u);     // 0.9, 0x82048198
constexpr float kFlashMin = std::bit_cast<float>(0x3DCCCCCDu);       // 0.1, 0x8215C720
constexpr int32_t kMinNoShowFrames = 4;

// The bolt's shape (meAddBranch): each segment 15 to 115 long, straight down and out by the sines of two angles that
// turn 30 to 40 degrees either way each segment; a new branch forks with chance 0.2, up to 12 branches and 100 points.
constexpr float kSegmentMin = 15.0f;                                    // 0x82109684
constexpr float kSegmentRange = 100.0f;                                 // 0x8215C72C
constexpr float kTurnMin = 30.0f;                                       // 0x820E74F4
constexpr float kBranchChance = std::bit_cast<float>(0x3E4CCCCDu);     // 0.2, 0x820C92DC
constexpr int32_t kMaxBranches = 12;
constexpr int32_t kMaxPoints = 100;

// A turn of 30 to 40 degrees in radians, from a number in 0..1.
float Turn(float random) {
  return (random * 10.0f + kTurnMin) * ml::kDegreesToRadians;
}

// The angle turned one way or the other, as a number in 0..1 falls below a half or not.
float TurnedAngle(float angle, float turn, float random) {
  return random < 0.5f ? turn + angle : angle - turn;
}

}  // namespace

// lightning_GetFunctions(): the lightning component's function table (0x82BDAFF4).
weatherComponentFunctions_s* lightning_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({lightning_SizeOf, meLightningConstructor, meLightningDestructor, meLightningReInitialise, meLightningTick, weatherComponentsLightning_Render, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_8229DAF8, lightning_GetFunctions);

// lightning_SizeOf(): the bytes of a lightningInstance.
uint32_t lightning_SizeOf() {
  return sizeof(lightningInstance);
}
DETIP_NATIVE(sub_8229DB08, lightning_SizeOf);

// meLightningConstructor(instance, definition, weather, listHead): the base linked in, then the texture and the vertex
// buffer. Returns 1 on failure.
int32_t meLightningConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, lightning_GetFunctions(), weather, listHead, [&] {
    As<lightningInstance>(instance)->vertexBuffer = nullptr;
    return meLightningReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_8229DB10, meLightningConstructor);

// meLightningDestructor(instance): the vertex buffer released, the texture closed and the instance unlinked. Unlike the
// other destructors it does not test the instance.
void meLightningDestructor(weatherComponentBaseInstance_s* instance) {
  lightningInstance* bolt = As<lightningInstance>(instance);
  if (bolt->vertexBuffer != nullptr) {
    gpu::D3DResource_Release(bolt->vertexBuffer);
  }
  if (bolt->texture != nullptr) {
    asset::assetManCloseData(bolt->texture);
  }
  base_Destructor(instance);
}
DETIP_NATIVE(sub_8229DB88, meLightningDestructor);

// meLightningReInitialise(instance, definition): no bolt built yet, the texture opened and a new vertex buffer made (the
// old one is not released). Returns 1 without an instance or a definition.
int32_t meLightningReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  lightningInstance* bolt = As<lightningInstance>(instance);
  bolt->created = 0;
  bolt->texture = OpenTexture(DefinitionAs<lightningDefinition_s>(definition)->textureAid);
  bolt->vertexBuffer = gpu::D3DDevice_CreateVertexBuffer(kVertexBufferBytes, kVertexBufferUsage, kVertexBufferPool);
  return 0;
}
DETIP_NATIVE(sub_8229DBE0, meLightningReInitialise);

// meLightningTick(instance): the flash runs down; out of a storm the lightning stops. Starting, the first strike waits
// 10 to 20 seconds. When the wait is over (and the flash has been off for more than four frames) the bolt strikes: the
// next wait is drawn, the flash shows for 0.2 to 0.5 seconds, the bolt is placed within 54 degrees of the camera's
// heading, the thunder plays on the line towards it one unit from the camera, and the bolt's geometry is built. Every
// frame the flash's brightness is drawn again, 0.1 to 1.
void meLightningTick(weatherComponentBaseInstance_s* instance) {
  lightningInstance* bolt = As<lightningInstance>(instance);
  const weatherObject_s* weather = instance->parent;
  const float dt = SceneDeltaSeconds(weather->scene);
  const float shown = bolt->showTime - dt;
  bolt->showTime = std::max(0.0f, shown);

  if (!(weather->cloudCover.value > kStormLevel) || !(weather->precipitationLevel.value > kStormLevel)) {
    bolt->active = 0;
    return;
  }
  if (bolt->active == 0) {
    const float random = RandomUnit();
    bolt->showTime = 0.0f;
    bolt->active = 1;
    bolt->lightningDelay = random * kStrikeDelay + kStrikeDelay;
    return;
  }

  const float delay = bolt->lightningDelay - dt;
  bolt->lightningDelay = delay;
  if (!(delay > 0.0f) && bolt->noShowFrames > kMinNoShowFrames) {
    ml::mlVec camera;
    AssetIdString thunderName;

    bolt->lightningDelay = RandomUnit() * kStrikeDelay + kStrikeDelay;
    const float showRandom = RandomUnit();
    app::appScene_s* sfxScene = instance->parent->scene;
    bolt->showTime = showRandom * kShowTimeRange + kShowTimeMin;

    drawcommon::drawCommonGetPrevCamPos(&camera);
    const ml::mlVec& direction = cam::camMainGetWorkspace()->dirVec;
    const float directionX = direction.x;
    const float directionZ = direction.z;
    const float headingRandom = RandomUnit();
    const float cameraHeading = math::mathATan2(directionX, directionZ);
    const float heading = cameraHeading + headingRandom * kHeadingRange - kHeadingHalf;
    const float distance = RandomUnit() * kDistance + kDistance;
    const float sine = math::mathSin(heading);
    const float cosine = math::mathCos(heading);
    bolt->lightningPos = {camera.x + sine * distance, kHeight, camera.z + cosine * distance};

    // The thunder: one unit from the camera towards the bolt.
    libcmt::strncpy_s(thunderName, sizeof(AssetIdString), audio::audioMainGetWeatherCue(audio::kWeatherCueThunder), sizeof(AssetIdString) - 1);
    cam::camMainGetPos(&camera);
    const float lengthSquared = LengthSq(bolt->lightningPos);
    const float inverse = ml::mlFastInvSqrt(lengthSquared);
    const float towardsX = bolt->lightningPos.x * inverse;
    const float towardsY = bolt->lightningPos.y * inverse;
    const float towardsZ = inverse * bolt->lightningPos.z;
    ml::mlVec soundPosition{towardsX + camera.x, camera.y + towardsY, camera.z + towardsZ};
    uint32_t token = audio::audioCueIdGetToken(thunderName);
    scene::sceneSfxOneShotHash(sfxScene, &token, &soundPosition, nullptr, 1.0f);
    meCreateLightning(bolt, &bolt->lightningPos);
    bolt->created = 1;
  }

  // Frame rate fix: the original draws a new brightness every frame, so above 30 fps the flash flickered faster. The
  // number is still drawn every frame (the game's other random numbers follow it) and taken on a console frame.
  const float flash = RandomUnit() * kFlashRange + kFlashMin;
  if (frame_rate::ConsoleFrameDue()) {
    bolt->alpha = std::min(flash, 1.0f);
  }
}
DETIP_NATIVE(sub_8229DC60, meLightningTick);

// meAddBranch(bolt, start, length, angleX, angleZ): a branch of the bolt grown from start: its index recorded in
// branchIndices, then up to length points, each a segment down from the last and out along x and z by the sines of the
// two angles, which turn at random after each point. A point below the ground ends the branch early. After a point a
// new branch may fork from it (its length, 1 to 10 points and no more than the points left, recorded in branchLengths).
// Returns the points the branch got: length, or the index of the point below the ground counted from the start.
//
// As in the original, nothing bounds the branch to the 100 points or the 12 branch slots but the callers' lengths.
int32_t meAddBranch(lightningInstance* bolt, const ml::mlVec* start, int32_t length, float angleX, float angleZ) {
  bolt->lightningPoints[bolt->nextBranchIdx] = *start;
  bolt->branchIndices[bolt->numBranches] = static_cast<uint8_t>(bolt->nextBranchIdx);
  const int32_t branches = bolt->numBranches;
  const int32_t first = bolt->nextBranchIdx;
  const int32_t end = first + length;
  bolt->nextBranchIdx = end;
  bolt->numBranches = branches + 1;

  for (int32_t i = first + 1; i < end; ++i) {
    const ml::mlVec* previous = &bolt->lightningPoints[i - 1];
    ml::mlVec* point = &bolt->lightningPoints[i];
    const float segment = RandomUnit() * kSegmentRange + kSegmentMin;
    const float sineX = math::mathSin(angleX);
    const float sineZ = math::mathSin(angleZ);
    *point = {previous->x + sineX * segment, previous->y - segment, previous->z + sineZ * segment};
    if (point->y < 0.0f) {
      return i - first;
    }

    const float turnX = Turn(RandomUnit());
    angleX = TurnedAngle(angleX, turnX, RandomUnit());
    const float randomZ = maths::mathRandF();
    const float turnZ = Turn(randomZ);
    const float sideZ = maths::mathRandF();
    angleZ = TurnedAngle(angleZ, turnZ, sideZ);

    const float fork = maths::mathRandF();
    if (fork < kBranchChance && bolt->numBranches < kMaxBranches) {
      const float random = RandomUnit();
      const float room = static_cast<float>(kMaxPoints - bolt->nextBranchIdx);
      const float wanted = static_cast<float>(static_cast<int32_t>(random * 10.0f + 1.0f));
      const int32_t forkLength = fpu::ConvertToInt32TowardZero(std::min(wanted, room));
      if (forkLength > 1) {
        const int32_t branch = bolt->numBranches;
        const int32_t made = meAddBranch(bolt, point, forkLength, angleX, angleZ);
        bolt->branchLengths[branch] = static_cast<uint8_t>(made);
      }
    }
  }
  return length;
}
DETIP_NATIVE(sub_8229E2B8, meAddBranch);

namespace {

// The bolt's shape: its trunk of 40 points leaning by up to a quarter either way on x and z and ending no higher than
// the ground's -100; each branch drawn as a ribbon 15 wide for the trunk and 7 to 10 for the others, its texture's u
// running a tenth of each step's length over the width.
constexpr int32_t kTrunkPoints = 40;
constexpr float kLeanScale = 0.5f;                                      // 0x820CC70C
constexpr float kLeanHalf = 0.25f;                                      // 0x8212F904
constexpr float kGround = -100.0f;                                      // 0x8215C71C
constexpr float kTrunkWidth = 15.0f;                                    // 0x82109684
constexpr float kBranchWidthMin = 7.0f;                                 // 0x82161188
constexpr float kBranchWidthRange = 3.0f;                               // 0x8212B3DC
constexpr float kTexturePerStep = std::bit_cast<float>(0x3DCCCCCDu);    // 0.1, 0x8215C720
constexpr float kFirstNudge = std::bit_cast<float>(0x3DCCCCCDu);        // 0.1, the first pair's second vertex along x
constexpr float kStartV = 0.5f;                                         // 0x820CC70C

// A ribbon vertex: its position and texture coordinates.
struct BoltVertex {
  float x;
  float y;
  float z;
  float u;
  float v;
};
static_assert(sizeof(BoltVertex) == 20);

BoltVertex VertexAt(const ml::mlVec& point, float u, float v) {
  return {point.x, point.y, point.z, u, v};
}

void SetPosition(BoltVertex& vertex, const ml::mlVec& point) {
  vertex.x = point.x;
  vertex.y = point.y;
  vertex.z = point.z;
}

}  // namespace

// meCreateLightning(bolt, position) (sub_8229E5D0): the bolt's branches grown from position (the trunk first, which
// forks the rest) and its vertex buffer filled: each branch a strip that starts and ends on a repeated vertex, so the
// branches draw as one strip. A point's pair spreads across the cross product of its step and its position. Ends with
// the vertices to draw.
void meCreateLightning(lightningInstance* bolt, const ml::mlVec* position) {
  bolt->nextBranchIdx = 0;
  bolt->numBranches = 0;
  const ml::mlVec start = *position;
  const float leanX = RandomUnit() * kLeanScale - kLeanHalf;
  const float leanZ = RandomUnit() * kLeanScale - kLeanHalf;
  const uint8_t trunk = static_cast<uint8_t>(meAddBranch(bolt, &start, kTrunkPoints, leanX, leanZ));
  bolt->branchLengths[0] = trunk;
  float& end = bolt->lightningPoints[trunk].y;
  end = std::min(end, kGround);
  bolt->numVertsToDraw = 0;

  auto* out = static_cast<BoltVertex*>(render::renderLockVertexBuffer(bolt->vertexBuffer));
  for (int32_t branch = 0; branch < bolt->numBranches; ++branch) {
    const int32_t first = bolt->branchIndices[branch];
    *out = VertexAt(bolt->lightningPoints[first], 0.0f, kStartV);
    BoltVertex* pair = out + 1;
    const float width = branch == 0 ? kTrunkWidth : RandomUnit() * kBranchWidthRange + kBranchWidthMin;
    float u = 0.0f;
    for (int32_t point = 0; point < bolt->branchLengths[branch]; ++point) {
      const ml::mlVec& at = bolt->lightningPoints[first + point];
      BoltVertex& a = pair[0];
      BoltVertex& b = pair[1];
      ml::mlVec side{};
      if (point != 0) {
        const BoltVertex& previous = pair[-2];
        const ml::mlVec step = at - ml::mlVec{previous.x, previous.y, previous.z};
        const ml::mlVec across = Cross(step, at);
        side = across * (width / Length(across));
        u += Length(step) / width * kTexturePerStep;
      }
      SetPosition(a, at + side);
      SetPosition(b, at - side);
      if (point == 0) {
        b.x += kFirstNudge;
      }
      a.u = u;
      b.u = u;
      a.v = 0.0f;
      b.v = 1.0f;
      pair += 2;
    }
    // The strip's last vertex repeated, so the next branch starts a new strip.
    pair[0] = pair[-1];
    out = pair + 1;
    bolt->numVertsToDraw += 2 * (bolt->branchLengths[branch] + 1);
  }
  render::renderUnlockVertexBuffer(bolt->vertexBuffer);
}
DETIP_NATIVE(sub_8229E5D0, meCreateLightning);

}  // namespace detip::native::weather
