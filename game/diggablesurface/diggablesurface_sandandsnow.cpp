// diggablesurface_sandandsnow, native: sand and snow poured on and taken off the surface: the brush of this box (sent
// to the others) and the brush itself, the brush sent to the other boxes and a brush another box sent.

#include <cmath>

#include "game/app/app_access.h"
#include "game/avatar/avatar_types.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/diggablesurface/diggablesurface_net.h"
#include "game/diggablesurface/diggablesurface_net_pending.h"
#include "game/diggablesurface/diggablesurface_support.h"
#include "game/ml/ml_net/ml_net.h"
#include "game/modding/packets/ground_layer.h"
#include "game/net/net_pack.h"
#include "game/pinatajuice/pinatajuice_netsync_support.h"
#include "core/native.h"

namespace detip::native::diggablesurface {

using namespace constant;

namespace {

// The sand and snow brush's modes (2 and above 3 do nothing).
constexpr uint32_t kSandModeRemove = 0;  // take the amount off
constexpr uint32_t kSandModeAdd = 1;     // pour the amount on: it covers grass, long grass and the other of sand and snow
constexpr uint32_t kSandModeClear = 3;   // set it to 0

// Which of the two it works on.
constexpr uint32_t kSnow = 1;

// A value kept to 0..1 by two selects (a NaN gives 0).
float Clamp01(float value) {
  return std::min(std::max(0.0f, value), 1.0f);
}

}  // namespace

// diggablesurfaceSandAndSnowApplyLocalBrush(surface, pos, radius, mode, which, lock): the sand or snow brush of this
// box: sent to the others (when this box hosts the current group's session or plays alone, and the surface is the
// garden's), applied, then the A* nodes over its box and the tag counts.
void diggablesurfaceSandAndSnowApplyLocalBrush(diggablesurfaceInst_s* surface, const mlVec* pos, float radius, uint32_t mode, uint32_t which, uint32_t lock) {
  if (IsHostingOrAlone(live::liveSessionsGetCurrentGroup()) && surface->garden == garden::gardenMainGetGarden()) {
    diggablesurfaceSandAndSnow_meSendApplyBrush(pos, radius, mode, which);
  }
  mlVec boxMin;
  mlVec boxMax;
  diggablesurfaceSandAndSnow_meApplyBrush(surface, pos->x, pos->z, radius, mode, which, &boxMin, &boxMax, lock);
  diggablesurfaceAStarUpdateXZBox(surface, &boxMin, &boxMax, 1, 1);
  surface->tagCountCacheInvalid = 1;
}
DETIP_NATIVE(sub_823046F8, diggablesurfaceSandAndSnowApplyLocalBrush);

// diggablesurfaceSandAndSnow_meApplyBrush(surface, x, z, radius, mode, which, boxMin, boxMax, lock): sand (which 0) or
// snow (1) poured on, taken off or cleared within radius of (x, z), by sqrt(radius^2 - d^2) per vertex (a dome: radius
// at the centre, 0 at the edge) and kept to 0..1. Vertices with mud take only Remove and Clear; the surface's border
// vertices are never touched. Afterwards the fin bytes of the box are rebuilt (locking as asked), its corners written
// to boxMin and boxMax when given, the snow area marked for rebuilding, and the attribute and fin dirty rectangles set.
void diggablesurfaceSandAndSnow_meApplyBrush(diggablesurfaceInst_s* surface, float x, float z, float radius, uint32_t mode, uint32_t which, mlVec* boxMin, mlVec* boxMax, uint32_t lock) {
  diggableSurfaceField_s& field = surface->field;
  const float maxHalfWidth = static_cast<float>(garden::gardenMainGetMaxHalfSize(surface->garden));
  surface->fieldsDirty = 1;
  int32_t lowX;
  int32_t lowZ;
  int32_t highX;
  int32_t highZ;
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x - radius), Int(z - radius), &lowX, &lowZ);
  diggablesurfaceInstGetClampedVertexCoordsFromWorldPosition(surface, Int(x + radius), Int(z + radius), &highX, &highZ);
  const int32_t x0 = ClampVertex(lowX - 1);
  const int32_t z0 = ClampVertex(lowZ - 1);
  const int32_t x1 = ClampVertex(highX + 1);
  const int32_t z1 = ClampVertex(highZ + 1);
  const bool pours = mode == kSandModeAdd;
  const bool sand = which < kSnow;
  const modding::packets::FieldWrite write(surface, {x0, z0, x1, z1}, modding::packets::PourDisc{.x = maxHalfWidth + x, .z = maxHalfWidth + z, .radius = radius, .bases = {false, false, pours && sand, pours && !sand}});  // native only: whose sand or snow it is
  for (int32_t vz = z0; vz <= z1; ++vz) {
    const float xOffset = maxHalfWidth + x;
    const float zOffset = maxHalfWidth + z;
    const float row = static_cast<float>(vz);
    for (int32_t vx = x0; vx <= x1; ++vx) {
      const uint32_t vertex = Vertex(vx, vz);
      const float width = surface->width;
      const float toGrid = kVerticesPerSide / width;
      const float cellSize = width * kOneOverGridVertices;
      const float mud = field.mudField[vertex];
      const float fx = static_cast<float>(vx) - xOffset * toGrid + 0.5f;
      const float fz = row - zOffset * toGrid + 0.5f;
      const float distance = std::sqrt(fx * fx + fz * fz) * cellSize;
      if (mud > 0.0f && mode != kSandModeRemove && mode != kSandModeClear) {
        continue;
      }
      if (!(distance < radius)) {
        continue;
      }
      if (vx == 0 || vz == 0 || vx == kLastVertex || vz == kLastVertex) {
        continue;
      }
      const float amount = std::sqrt(radius * radius - distance * distance);
      float& sandValue = field.sandField[vertex];
      float& snowValue = field.snowField[vertex];
      float& grass = field.grassLengthField[vertex];
      float& longGrass = field.longGrassLengthField[vertex];
      if (mode == kSandModeRemove) {
        if (sand) {
          sandValue = Clamp01(sandValue - amount);
        } else {
          snowValue = Clamp01(snowValue - amount);
        }
      } else if (mode == kSandModeAdd) {
        if (sand) {
          const float poured = Clamp01(sandValue + amount);
          sandValue = poured;
          if (poured > 0.0f) {
            grass = 0.0f;
            longGrass = 0.0f;
            snowValue = 0.0f;
          }
        } else {
          const float poured = Clamp01(amount + snowValue);
          snowValue = poured;
          if (poured > 0.0f) {
            grass = 0.0f;
            sandValue = 0.0f;
            longGrass = 0.0f;
          }
        }
      } else if (mode == kSandModeClear) {
        if (sand) {
          sandValue = 0.0f;
        } else {
          snowValue = 0.0f;
        }
      }
    }
  }
  diggablesurfaceUpdateLongGrassXZBox(surface, x0, z0, x1, z1, lock);
  if (boxMin != nullptr) {
    diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x0, z0, boxMin);
  }
  if (boxMax != nullptr) {
    diggablesurfaceInstGetWorldPositionFromVertexCoords(surface, x1, z1, boxMax);
  }
  surface->snowAreaFieldDirty = 1;
  diggablesurfaceInstUpdateAttributeTextureDirtyRectangle(surface, x0, z0, x1, z1);
  diggablesurfaceInstClampVertexCoords(surface, x0, z0, x1, z1);
}
DETIP_NATIVE(sub_823047D0, diggablesurfaceSandAndSnow_meApplyBrush);

namespace {

constexpr float kMaxRemoteRadius = 200.5f;  // 0x82161A30: wider brushes are not sent
constexpr uint32_t kMsgSandOrSnowBrush = 69;
constexpr uint32_t kPositionXZBits = 30;
constexpr uint32_t kDefIdSurfaceOwner = 23;  // the background object class that owns the ground
constexpr int32_t kSceneStateActive = 1;

}  // namespace

// diggablesurfaceSandAndSnow_meSendApplyBrush(pos, radius, mode, which): the sand or snow brush sent (message 69) to
// every member in use of the current group's session while it is in the lobby, activating or active, for a radius under
// 200.5.
void diggablesurfaceSandAndSnow_meSendApplyBrush(const ml::mlVec* pos, float radius, uint32_t mode, uint32_t which) {
  if (!(radius < kMaxRemoteRadius)) {
    return;
  }
  uint8_t* buffer = pinatajuice::netsync::GetDataBuffer(1u);
  const uint32_t bits = diggablesurfaceNetCompressSandOrSnowTo(buffer, pos, radius, mode, which == kSnow ? 1u : 0u);
  pinatajuice::netsync::SendToMembersOf(live::liveSessionsGetCurrentGroup(), kMsgSandOrSnowBrush, buffer, bits);
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82304C10, diggablesurfaceSandAndSnow_meSendApplyBrush);

// diggablesurfaceSandAndSnowHandleRemoteBrush(msg, offset): a sand or snow brush another box sent, unpacked (radius,
// mode, x and z against the active scene, snow) and applied to the garden's surface as this box's own brush (sent on
// when this box hosts). y is 0. (The original reads into frame words it does not clear first; they are cleared here.)
void diggablesurfaceSandAndSnowHandleRemoteBrush(const live::liveMsg_s* msg, uint32_t offset) {
  uint8_t* buffer = pinatajuice::netsync::UnpackLiveMsg(msg, offset);
  diggablesurfaceNetPacks_s* packs = diggablesurfaceNetGetPacks();
  float radius = 0.0f;
  uint32_t mode = 0;
  uint32_t snow = 0;
  mlVec pos{0.0f, 0.0f, 0.0f};
  net::netPackInstCompressFrom(&packs->brush, buffer, &radius, 0u, 0u);
  net::netPackInstCompressFrom(&packs->brush, buffer, &mode, 1u, 0u);
  const uint32_t at = packs->brush.sizeInBits;
  ml::mlNetPosXZCompressFrom(buffer, &pos, at, app::appSceneGetSceneInState(kSceneStateActive), 0);
  net::netPackPinataCompressBoolFrom(buffer, &snow, at + kPositionXZBits);
  pos.y = 0.0f;
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(garden::gardenMainGetScene(garden::gardenMainGetGarden()));
  if (background != nullptr && background->objectInstance.defId == kDefIdSurfaceOwner) {
    diggablesurfaceInst_s* surface = avatar::avatarInstGetDiggableSurface(background);
    if (surface != nullptr) {
      diggablesurfaceSandAndSnowApplyLocalBrush(surface, &pos, radius, mode, snow != 0 ? 1u : 0u, 1);
    }
  }
  pinatajuice::netsync::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82304D90, diggablesurfaceSandAndSnowHandleRemoteBrush);

}  // namespace detip::native::diggablesurface
