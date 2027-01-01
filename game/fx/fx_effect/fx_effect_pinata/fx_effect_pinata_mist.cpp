// fx_effect_pinata_mist, native: the morning mist, blocks of mist over the garden (its construction, destructor, tick
// and messages). Its draw set up and draw drive the GPU and are not native.

#include <algorithm>
#include <bit>
#include <cstring>

#include "game/app/app_access.h"
#include "game/draw/draw_device_pending.h"
#include "game/fx/fx_effect/fx_effect_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/scene/scene_misc.h"
#include "core/native.h"

namespace detip::native::fx {

namespace {

// The mist's effect list, and its grid: 7 by 7 blocks of 100 units from -350, each 61 points scattered over its square,
// set on the floor (no lower than -2.5) and raised 3.8. Its bounds reach 8 units past the square and 3.8 above and below
// its points' lowest height.
constexpr uint32_t kEffectList = 15;
constexpr uint32_t kGridSide = 7;
constexpr uint32_t kBlockPoints = 61;
constexpr float kGridStart = -350.0f;  // 0x82161C48
constexpr float kBlockSize = 100.0f;   // 0x8215C72C
constexpr float kLowestFloor = -2.5f;  // 0x82161A78
constexpr float kRise = 3.8f;          // 0x82161A6C
constexpr float kMargin = 8.0f;        // 0x82152408
constexpr float kFarSide = 108.0f;     // 0x82161C44, the block's size and the margin
constexpr float kNoHeight = 100000.0f; // 0x82161228, above any point

// A point's four vertices: its position each time with a corner's texture coordinates (the draw spreads them).
struct MistVertex {
  float x;
  float y;
  float z;
  float u;
  float v;
};
static_assert(sizeof(MistVertex) == 20);

constexpr float kCorners[4][2] = {{0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}};

// The vertex buffer header's words as the constructor fills them inline: a vertex buffer of one reference, and its size
// word (0x13121 rotated right by 4).
constexpr uint32_t kBufferCommon = 0x00100001u;
constexpr uint32_t kBufferSizeWord = std::rotr(0x13121u, 4);

// A block's points made in a new vertex buffer, scattered over the square from (x, z): its lowest point's height.
float FillBlock(effectPinataMistBlock_s* block, app::appScene_s* scene, float x, float z) {
  gpu::D3DVertexBuffer* buffer = render::renderCreateVertexBuffer(kBlockPoints * 4 * sizeof(MistVertex), kBufferCommon, kBufferSizeWord);
  block->vertexBuffer = buffer;
  auto* out = static_cast<uint8_t*>(render::renderLockVertexBuffer(buffer));
  float lowest = kNoHeight;
  for (uint32_t point = 0; point < kBlockPoints; ++point) {
    ml::mlVec pos{};
    pos.x = x + (ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f) * kBlockSize;
    pos.y = 0.0f;
    pos.z = z + (ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr()) - 1.0f) * kBlockSize;
    scene::sceneExtentGetSafeFloorPositionFromXZ(app::appSceneGetExtent(scene), &pos);
    const float height = std::max(kLowestFloor, pos.y) + kRise;
    for (const auto& corner : kCorners) {
      const MistVertex vertex{pos.x, height, pos.z, corner[0], corner[1]};
      std::memcpy(out, &vertex, sizeof(vertex));
      out += sizeof(vertex);
    }
    lowest = std::min(lowest, height);
  }
  render::renderUnlockVertexBuffer(buffer);
  return lowest;
}

}  // namespace

// effectPinataMist::effectPinataMist(this, scene, aid) (sub_824C4530): the mist's 49 blocks built row by row (z, then x)
// from the thread's random numbers, two a point, each block's bounds kept for the draw's culling; its texture opened,
// shown at any distance and in any frustum. Its alpha is the weather's to set. Returns this.
effectPinataMist* effectPinataMist__effectPinataMist(void* memory, app::appScene_s* scene, const char* aid) {
  auto* self = static_cast<effectPinataMist*>(memory);
  effectBase__effectBase(&self->base, scene, kEffectList);
  self->base.vtable = effectPinataMistGetFuncs();
  effectPinataMistBlock_s* block = self->blocks;
  float z = kGridStart;
  for (uint32_t row = 0; row < kGridSide; ++row) {
    float x = kGridStart;
    for (uint32_t column = 0; column < kGridSide; ++column) {
      const float lowest = FillBlock(block, scene, x, z);
      block->pointCount = kBlockPoints;
      block->boundsMin[0] = x - kMargin;
      block->boundsMin[1] = lowest - kRise;
      block->boundsMin[2] = z - kMargin;
      block->boundsMax[0] = x + kFarSide;
      block->boundsMax[1] = lowest + kRise;
      block->boundsMax[2] = (z + kBlockSize) + kMargin;
      x += kBlockSize;
      ++block;
    }
    z += kBlockSize;
  }
  self->texture = static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
  self->kill = 0;
  self->base.flags = self->base.flags | kEffectAlwaysInFrustum | kEffectAnyDistance;
  return self;
}
DETIP_NATIVE(sub_824C4530, effectPinataMist__effectPinataMist);

// effectPinataMist's vtable (0x821376AC). Its draw set up and draw drive the GPU.
const effectFuncs_s* effectPinataMistGetFuncs() {
  static const effectFuncs_s* const table = NewEffectFuncs({DeletingDestructorSlot<effectPinataMist__vector_deleting_dtor>, TickSlot<effectPinataMist__tick>, nullptr, nullptr, SendMsgSlot<effectPinataMist__sendMsg>});
  return table;
}

// effectPinataMist::`vector deleting destructor'(this, flags): the destructor, and the memory freed when bit 0 of flags
// asks. Returns this.
effectPinataMist* effectPinataMist__vector_deleting_dtor(effectPinataMist* self, uint32_t flags) {
  return DeletingDestructor(effectPinataMist__dtor, self, flags);
}
DETIP_NATIVE(sub_824C4908, effectPinataMist__vector_deleting_dtor);

// effectPinataMist::~effectPinataMist(this): its texture closed and the vertex buffers of its 49 mist blocks released,
// then the base.
void effectPinataMist__dtor(effectPinataMist* self) {
  db::dbTexture_s* texture = self->texture;
  self->base.vtable = effectPinataMistGetFuncs();
  CloseAsset(texture);
  for (effectPinataMistBlock_s& block : self->blocks) {
    ReleaseResource(block.vertexBuffer.get());
  }
  DestructEffectBase(&self->base);
}
DETIP_NATIVE(sub_824C4958, effectPinataMist__dtor);

// effectPinataMist::tick(this, dt): the kill flag, which ends the effect when set.
int32_t effectPinataMist__tick(effectPinataMist* self, [[maybe_unused]] float dt) {
  return static_cast<int32_t>(self->kill);
}
DETIP_NATIVE(sub_824C49F8, effectPinataMist__tick);

// effectPinataMist::sendMsg(this, msg): a kill sets the kill flag.
void effectPinataMist__sendMsg(effectPinataMist* self, const obj::objMsg_s* msg) {
  if (msg->id != kMsgKill) {
    return;
  }
  self->kill = 1;
}
DETIP_NATIVE(sub_824C4E28, effectPinataMist__sendMsg);

}  // namespace detip::native::fx
